/* Offer one file that does not exist yet, as an archive manager does.
 * direct-save NAME [refuse] */
#include <gtk/gtk.h>
#include <string.h>

static const char *name;
static gboolean refuse;

static void begin(GtkWidget *widget, GdkDragContext *context, gpointer data) {
  (void)widget;
  (void)data;
  gdk_property_change(gdk_drag_context_get_source_window(context),
                      gdk_atom_intern_static_string("XdndDirectSave0"),
                      gdk_atom_intern_static_string("text/plain"), 8,
                      GDK_PROP_MODE_REPLACE, (const guchar *)name, (gint)strlen(name));
}

static void send(GtkWidget *widget, GdkDragContext *context, GtkSelectionData *reply,
                 guint info, guint time, gpointer data) {
  (void)widget;
  (void)info;
  (void)time;
  (void)data;
  guchar *uri = NULL;
  gint length = 0;
  g_autofree char *path = NULL;
  if (gdk_property_get(gdk_drag_context_get_source_window(context),
                       gdk_atom_intern_static_string("XdndDirectSave0"),
                       gdk_atom_intern_static_string("text/plain"), 0, 4096, FALSE,
                       NULL, NULL, &length, &uri)) {
    g_autofree char *text = g_strndup((const char *)uri, (gsize)length);
    path = g_filename_from_uri(text, NULL, NULL);
  }
  g_free(uri);
  gboolean saved = !refuse && path && g_file_set_contents(path, "extracted", -1, NULL);
  gtk_selection_data_set(reply, gtk_selection_data_get_target(reply), 8,
                         (const guchar *)(saved ? "S" : "E"), 1);
}

static void end(GtkWidget *widget, GdkDragContext *context, gpointer data) {
  (void)widget;
  (void)context;
  (void)data;
  g_print("ended\n");
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  if (argc < 2) {
    return 2;
  }
  name = argv[1];
  refuse = argc > 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  GtkTargetEntry target = {(char *)"XdndDirectSave0", 0, 0};
  GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  GtkWidget *box = gtk_event_box_new();
  gtk_window_set_title(GTK_WINDOW(window), "Direct save source");
  gtk_window_set_default_size(GTK_WINDOW(window), 120, 80);
  gtk_container_add(GTK_CONTAINER(window), box);
  gtk_drag_source_set(box, GDK_BUTTON1_MASK, &target, 1, GDK_ACTION_COPY);
  g_signal_connect(box, "drag-begin", G_CALLBACK(begin), NULL);
  g_signal_connect(box, "drag-data-get", G_CALLBACK(send), NULL);
  g_signal_connect(box, "drag-end", G_CALLBACK(end), NULL);
  g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  gtk_widget_show_all(window);
  gtk_main();
  return 0;
}
