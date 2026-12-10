#if defined(__linux__) && !defined(__ANDROID__)
#define _GNU_SOURCE
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct {
  Display *(*open)(const char *);
  int (*close)(Display *);
  Atom (*intern)(Display *, const char *, Bool);
  Window (*create)(Display *, Window, int, int, unsigned, unsigned, unsigned,
                   unsigned long, unsigned long);
  int (*select_input)(Display *, Window, long);
  int (*change_property)(Display *, Window, Atom, Atom, int, int, const unsigned char *,
                         int);
  int (*window_event)(Display *, Window, long, XEvent *);
  int (*set_owner)(Display *, Atom, Window, Time);
  Window (*get_owner)(Display *, Atom);
  int (*send_event)(Display *, Window, Bool, long, XEvent *);
  int (*flush)(Display *);
  int (*pending)(Display *);
  int (*next_event)(Display *, XEvent *);
  int (*connection)(Display *);
} Xlib;

static int load_xlib(Xlib *x) {
  void *library = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
  if (!library) {
    return 0;
  }

  struct {
    void **slot;
    const char *name;
  } symbols[] = {{(void **)&x->open, "XOpenDisplay"},
                 {(void **)&x->close, "XCloseDisplay"},
                 {(void **)&x->intern, "XInternAtom"},
                 {(void **)&x->create, "XCreateSimpleWindow"},
                 {(void **)&x->select_input, "XSelectInput"},
                 {(void **)&x->change_property, "XChangeProperty"},
                 {(void **)&x->window_event, "XWindowEvent"},
                 {(void **)&x->set_owner, "XSetSelectionOwner"},
                 {(void **)&x->get_owner, "XGetSelectionOwner"},
                 {(void **)&x->send_event, "XSendEvent"},
                 {(void **)&x->flush, "XFlush"},
                 {(void **)&x->pending, "XPending"},
                 {(void **)&x->next_event, "XNextEvent"},
                 {(void **)&x->connection, "XConnectionNumber"}};

  for (size_t i = 0; i < sizeof symbols / sizeof *symbols; i++) {
    *symbols[i].slot = dlsym(library, symbols[i].name);
    if (!*symbols[i].slot) {
      return 0;
    }
  }
  return 1;
}

static long long monotonic_ms(void) {
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void answer(Xlib *x, Display *display, XSelectionRequestEvent *request,
                   const char *text, size_t length, Atom targets, Atom utf8,
                   Atom text_atom) {
  XEvent reply = {0};
  reply.xselection.type = SelectionNotify;
  reply.xselection.display = display;
  reply.xselection.requestor = request->requestor;
  reply.xselection.selection = request->selection;
  reply.xselection.target = request->target;
  reply.xselection.time = request->time;
  reply.xselection.property = None;
  Atom property = request->property ? request->property : request->target;
  if (request->target == targets) {
    Atom offered[] = {targets, utf8, XA_STRING, text_atom};
    x->change_property(display, request->requestor, property, XA_ATOM, 32,
                       PropModeReplace, (const unsigned char *)offered, 4);
    reply.xselection.property = property;
  } else if (request->target == utf8 || request->target == XA_STRING ||
             request->target == text_atom) {
    Atom type = request->target == XA_STRING ? XA_STRING : utf8;
    x->change_property(display, request->requestor, property, type, 8, PropModeReplace,
                       (const unsigned char *)text, (int)length);
    reply.xselection.property = property;
  }
  x->send_event(display, request->requestor, False, 0, &reply);
  x->flush(display);
}

static int supervise(const char *text, size_t length, long long clear_ms, int ready) {
  Xlib x;
  Display *display = load_xlib(&x) ? x.open(NULL) : NULL;
  if (!display) {
    return 0;
  }
  Window root = RootWindow(display, DefaultScreen(display));
  Window window = x.create(display, root, 0, 0, 1, 1, 0, 0, 0);
  Atom clipboard = x.intern(display, "CLIPBOARD", False);
  Atom targets = x.intern(display, "TARGETS", False);
  Atom utf8 = x.intern(display, "UTF8_STRING", False);
  Atom text_atom = x.intern(display, "TEXT", False);
  Atom stamp = x.intern(display, "ZIRAN_CLIPBOARD_TIME", False);
  x.select_input(display, window, PropertyChangeMask);
  x.change_property(display, window, stamp, XA_STRING, 8, PropModeAppend,
                    (const unsigned char *)"", 0);
  XEvent event;
  x.window_event(display, window, PropertyChangeMask, &event);
  Time owned_at = event.xproperty.time;
  x.set_owner(display, clipboard, window, owned_at);
  if (x.get_owner(display, clipboard) != window) {
    x.close(display);
    return 0;
  }
  unsigned char yes = 1;
  (void)!write(ready, &yes, 1);
  close(ready);
  long long deadline = clear_ms > 0 ? monotonic_ms() + clear_ms : 0;
  int fd = x.connection(display);
  for (;;) {
    while (x.pending(display)) {
      x.next_event(display, &event);
      if (event.type == SelectionClear &&
          event.xselectionclear.selection == clipboard) {
        x.close(display);
        return 1;
      }
      if (event.type == SelectionRequest &&
          event.xselectionrequest.selection == clipboard) {
        answer(&x, display, &event.xselectionrequest, text, length, targets, utf8,
               text_atom);
      }
    }
    int wait = -1;
    if (deadline) {
      long long left = deadline - monotonic_ms();
      if (left <= 0) {
        break;
      }
      wait = left > 1000 ? 1000 : (int)left;
    }
    struct pollfd watch = {fd, POLLIN, 0};
    if (poll(&watch, 1, wait) < 0 && errno != EINTR) {
      break;
    }
  }
  if (x.get_owner(display, clipboard) == window) {
    x.set_owner(display, clipboard, None, owned_at);
  }
  x.flush(display);
  x.close(display);
  return 1;
}

int zx_clipboard_copy_detached(const char *text, size_t length, long long clear_ms) {
  const char *display = getenv("DISPLAY");
  if (!display || !*display || length > 65536) {
    return 0;
  }
  char *copy = malloc(length ? length : 1);
  if (!copy) {
    return 0;
  }
  memcpy(copy, text, length);
  int ready[2];
  if (pipe2(ready, O_CLOEXEC)) {
    free(copy);
    return 0;
  }
  pid_t first = fork();
  if (first < 0) {
    close(ready[0]);
    close(ready[1]);
    free(copy);
    return 0;
  }
  if (first == 0) {
    close(ready[0]);
    setsid();
    pid_t second = fork();
    if (second != 0) {
      _exit(second < 0);
    }
    int null = open("/dev/null", O_RDWR | O_CLOEXEC);
    if (null >= 0) {
      dup2(null, STDIN_FILENO);
      dup2(null, STDOUT_FILENO);
      dup2(null, STDERR_FILENO);
    }
    supervise(copy, length, clear_ms, ready[1]);
    volatile char *wipe = copy;
    for (size_t i = 0; i < length; i++) {
      wipe[i] = 0;
    }
    _exit(0);
  }
  close(ready[1]);
  volatile char *wipe = copy;
  for (size_t i = 0; i < length; i++) {
    wipe[i] = 0;
  }
  free(copy);
  while (waitpid(first, NULL, 0) < 0 && errno == EINTR) {
  }
  unsigned char answer_byte = 0;
  ssize_t got;
  do {
    got = read(ready[0], &answer_byte, 1);
  } while (got < 0 && errno == EINTR);
  close(ready[0]);
  return got == 1 && answer_byte == 1;
}
#else
#include <stddef.h>

int zx_clipboard_copy_detached(const char *text, size_t length, long long clear_ms) {
  (void)text;
  (void)length;
  (void)clear_ms;
  return 0;
}
#endif
