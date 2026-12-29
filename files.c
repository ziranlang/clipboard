#define _GNU_SOURCE 1
#include "commands.h"
#include "services.h"
#include "../namespace/path-codec.h"
#include <glib.h>
#include <stdio.h>

/* The selection belongs to the UI window. Headless builds have no selection. */
__attribute__((weak)) int platform_file_offer(const char *, const char *, int);
__attribute__((weak)) const char *platform_file_read(int *);
__attribute__((weak)) int platform_file_drag(const char *);
__attribute__((weak)) void platform_file_enable_drops(void);
__attribute__((weak)) char *platform_file_drop_kind(int *, int *, int *);
__attribute__((weak)) char *platform_file_drop_action(int *, int *, int *);
__attribute__((weak)) void platform_file_enable_saves(void);
__attribute__((weak)) int platform_file_save(const char *);

typedef struct {
  int fd;
} FileRoot;

void *zx_clipboard_root(void) {
  FileRoot *root = g_new(FileRoot, 1);
  const char *path = getenv("ZX_NAMESPACE_ROOT");
  root->fd =
      path && *path ? open(path, O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW) : -1;
  return root;
}

void zx_clipboard_root_close(void *data) {
  FileRoot *root = data;
  if (root->fd >= 0) {
    close(root->fd);
  }
  g_free(root);
}

static ZxValue reply(ZxRuntime *r, const char *code, const char *message) {
  ZxValue result = zx_object(r, NULL, NULL, 0);
  zx_set(r, result, zx_utf8(r, "ok"), zx_boolean(!code));
  if (code) {
    zx_set(r, result, zx_utf8(r, "error"), zx_utf8(r, code));
    zx_set(r, result, zx_utf8(r, "message"), zx_utf8(r, message));
  }
  return result;
}

static char *transfer_text(ZxRuntime *r, ZxValue value, size_t limit) {
  if (value.type != ZX_STRING || !value.heap->length || value.heap->length > limit) {
    return NULL;
  }
  size_t length;
  char *data = zx_to_utf8_bytes(r, value, &length);
  if (length > limit || memchr(data, 0, length)) {
    free(data);
    return NULL;
  }
  return data;
}

static int from_uri(ZxRuntime *r, ZxValue value, const char *base,
                    char path[ZX_FS_PATH_CAPACITY]) {
  char *uri = transfer_text(r, value, 16384);
  if (!uri) {
    return EINVAL;
  }
  char *host = NULL;
  char *absolute = NULL;
  if (!strpbrk(uri, "\r\n?#")) {
    absolute = g_filename_from_uri(uri, &host, NULL);
  }
  free(uri);
  int error = 0;
  size_t n = strlen(base);
  if (!absolute || (host && *host && g_ascii_strcasecmp(host, "localhost"))) {
    error = EACCES;
  } else if (n > 1 && (strncmp(base, absolute, n) || absolute[n] != '/')) {
    error = EACCES;
  } else {
    const char *relative = absolute + (n > 1 ? n : 0);
    if (strlen(relative) >= ZX_FS_PATH_CAPACITY || !relative[0] || !relative[1]) {
      error = EINVAL;
    } else {
      strcpy(path, relative);
    }
  }
  g_free(absolute);
  g_free(host);
  return error;
}

/* Opt-in desktop references only. Never send a password or let a URI inject
 * another line into the GNOME or text/uri-list selection. */
static gboolean server_reference(const char *text) {
  if (!text || strpbrk(text, "\r\n\t ") || !g_utf8_validate(text, -1, NULL)) {
    return FALSE;
  }
  g_autoptr(GUri) uri = g_uri_parse(text, G_URI_FLAGS_HAS_PASSWORD, NULL);
  if (!uri || g_uri_get_password(uri) || g_uri_get_query(uri) ||
      g_uri_get_fragment(uri) || !g_uri_get_host(uri) || !*g_uri_get_host(uri)) {
    return FALSE;
  }
  const char *schemes[] = {"smb", "sftp", "ftp",    "ftps",    "dav", "davs",
                           "afp", "nfs",  "dav+sd", "davs+sd", NULL};
  const char *path = g_uri_get_path(uri);
  return path && *path && strcmp(path, "/") &&
         g_strv_contains(schemes, g_uri_get_scheme(uri));
}

static ZxValue map_files(ZxRuntime *r, FileRoot *root, ZxValue list, int importing,
                         int locations) {
  if (list.type != ZX_ARRAY || !list.heap->length ||
      list.heap->length > CLIPBOARD_FILE_LIMIT) {
    return reply(r, "invalid", "Invalid file list");
  }
  char proc[64], base[ZX_FS_PATH_CAPACITY];
  snprintf(proc, sizeof proc, "/proc/self/fd/%d", root->fd);
  ssize_t size = readlink(proc, base, sizeof base);
  if (size <= 0 || size >= (ssize_t)sizeof base) {
    return reply(r, "unavailable", "Cannot resolve namespace root");
  }
  base[size] = 0;
  ZxValue output = zx_array(r, NULL, 0);
  size_t total = 0;
  for (size_t i = 0; i < list.heap->length; i++) {
    ZxValue item = list.heap->items[i];
    if (locations && !strcmp(base, "/")) {
      g_autofree char *reference = transfer_text(r, item, 8192);
      if (server_reference(reference)) {
        total += strlen(reference) + 2;
        if (total > CLIPBOARD_URI_LIMIT) {
          return reply(r, "limit", "File list is too large");
        }
        zx_set(r, output, zx_number(i), item);
        continue;
      }
    }
    char path[ZX_FS_PATH_CAPACITY];
    int error = importing ? from_uri(r, item, base, path) : fs_decode(r, item, path);
    if (!error && (!path[0] || !path[1])) {
      error = EINVAL;
    }
    if (!error) {
      int fd = fs_open_rooted(root->fd, path);
      if (fd < 0) {
        error = errno;
      } else {
        close(fd);
      }
    }
    if (error) {
      const char *code = error == ENOENT   ? "missing"
                         : error == EINVAL ? "invalid"
                                           : "denied";
      return reply(r, code,
                   "File is missing or not accessible under the namespace root");
    }
    ZxValue mapped;
    if (importing) {
      mapped = fs_display(r, path);
    } else {
      char *absolute = g_build_filename(base, path, NULL);
      char *uri = g_filename_to_uri(absolute, NULL, NULL);
      g_free(absolute);
      if (!uri) {
        return reply(r, "invalid", "Cannot represent this file as a URI");
      }
      total += strlen(uri) + 2;
      if (total > CLIPBOARD_URI_LIMIT) {
        g_free(uri);
        return reply(r, "limit", "File list is too large");
      }
      mapped = zx_utf8(r, uri);
      g_free(uri);
    }
    zx_set(r, output, zx_number(i), mapped);
  }
  return output;
}

/* Give the source of a direct save the URI of a new file, or decline without one. */
static ZxValue save_drop(ZxRuntime *r, FileRoot *root, ZxValue target) {
  if (target.type != ZX_STRING) {
    platform_file_save(NULL);
    return reply(r, NULL, NULL);
  }
  char path[ZX_FS_PATH_CAPACITY], proc[64], base[ZX_FS_PATH_CAPACITY];
  int error = fs_decode(r, target, path);
  char *slash = error ? NULL : strrchr(path, '/');
  if (!slash || !slash[1]) {
    platform_file_save(NULL);
    return reply(r, "invalid", "Invalid destination");
  }
  snprintf(proc, sizeof proc, "/proc/self/fd/%d", root->fd);
  ssize_t size = readlink(proc, base, sizeof base - 1);
  g_autofree char *folder = g_strndup(path, (gsize)(slash - path + (slash == path)));
  int fd = size > 0 ? fs_open_rooted(root->fd, folder) : -1;
  struct stat found;
  if (fd < 0 || !fstatat(fd, slash + 1, &found, AT_SYMLINK_NOFOLLOW)) {
    int exists = fd >= 0;
    if (exists) {
      close(fd);
    }
    platform_file_save(NULL);
    return exists ? reply(r, "invalid", "A file with this name already exists")
                  : reply(r, "denied", "Destination folder is not accessible");
  }
  close(fd);
  base[size] = 0;
  g_autofree char *absolute = g_build_filename(base, path, NULL);
  g_autofree char *uri = g_filename_to_uri(absolute, NULL, NULL);
  return uri && platform_file_save(uri)
             ? reply(r, NULL, NULL)
             : reply(r, "unavailable", "The other application ended the drag");
}

ZxValue zx_clipboard_files(ZxRuntime *r, void *state, ClipboardCommand command,
                           const ZxValue *args, size_t count) {
  FileRoot *root = state;
  if (count != 4 || args[0].type != ZX_NUMBER ||
      args[0].number != CLIPBOARD_FILES_VERSION) {
    return zx_void();
  }
  if (command == CLIPBOARD_FILE_CAPABILITIES) {
    if (root->fd < 0) {
      return zx_number(0);
    }
    int capabilities = 0;
    if (platform_file_offer) {
      capabilities |= CLIPBOARD_CAN_WRITE;
    }
    if (platform_file_read) {
      capabilities |= CLIPBOARD_CAN_READ;
    }
    if (platform_file_drag) {
      capabilities |= CLIPBOARD_CAN_DRAG;
    }
    if (platform_file_drop_action && platform_file_enable_drops) {
      platform_file_enable_drops();
      capabilities |= CLIPBOARD_CAN_DROP;
    }
    return zx_number(capabilities);
  }
  if (!platform_file_offer) {
    return zx_void();
  }
  if (root->fd < 0) {
    return reply(r, "unavailable", "No configured namespace root");
  }
  if (command == CLIPBOARD_ACCEPT_SAVES || command == CLIPBOARD_SAVE_DROP) {
    if (!platform_file_enable_saves || !platform_file_save) {
      return zx_void();
    }
    if (command == CLIPBOARD_SAVE_DROP) {
      return save_drop(r, root, args[1]);
    }
    platform_file_enable_saves();
    return reply(r, NULL, NULL);
  }
  if (command == CLIPBOARD_EXPORT_URIS || command == CLIPBOARD_IMPORT_URIS) {
    return map_files(r, root, args[1], command == CLIPBOARD_IMPORT_URIS,
                     args[2].type == ZX_BOOLEAN && args[2].number);
  }
  if (command == CLIPBOARD_OFFER_FILES || command == CLIPBOARD_FILE_DRAG) {
    char *uris = transfer_text(r, args[1], CLIPBOARD_URI_LIMIT);
    char *gnome = transfer_text(r, args[2], CLIPBOARD_URI_LIMIT + 5);
    int ok = 0;
    if (uris && gnome && args[3].type == ZX_BOOLEAN) {
      if (command == CLIPBOARD_FILE_DRAG) {
        ok = platform_file_drag && platform_file_drag(uris);
      } else {
        ok = platform_file_offer(uris, gnome, args[3].number != 0);
      }
    }
    free(uris);
    free(gnome);
    return ok ? reply(r, NULL, NULL)
              : reply(r, "unavailable", "Cannot own the requested selection");
  }
  int format = 0, x = 0, y = 0;
  char *drop = NULL;
  const char *text = NULL;
  if (command == CLIPBOARD_FILE_DROP && platform_file_drop_action &&
      platform_file_enable_drops) {
    platform_file_enable_drops();
    int action = 0;
    text = drop = platform_file_drop_kind ? platform_file_drop_kind(&x, &y, &action)
                                          : platform_file_drop_action(&x, &y, &action);
    format = action > 2 ? action + 1 : action == 2 ? 3 : action == 1 ? 2 : 0;
  } else if (command == CLIPBOARD_READ_FILES && platform_file_read) {
    text = platform_file_read(&format);
  } else {
    return zx_void();
  }
  if (!text) {
    return reply(r, format < 0 ? "unavailable" : "empty",
                 format < 0 ? "File selection transfer failed" : "No files available");
  }
  ZxValue values[] = {zx_utf8(r, text), zx_number(format), zx_number(x), zx_number(y)};
  free(drop);
  return zx_array(r, values, 4);
}
