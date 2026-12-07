#include "deslizante.hpp"

#include <cmath>
#include <utility>

namespace {

struct Control {
    const Ajuste& ajuste;
    GtkLabel* valor;
    GtkRange* escala;
    bool ocupado = false;
    bool escribiendo = false;
    bool sincronizando = false;
    bool leer = true;
    int pendiente = -1;
    guint espera = 0;
};

Control* control(GtkWidget* caja)
{
    return static_cast<Control*>(g_object_get_data(G_OBJECT(caja), "control"));
}

void procesar(GtkWidget* caja);

void mostrar(Control* c, Nivel nivel)
{
    g_autofree char* texto = g_strdup_printf("%s%d%%", nivel.silenciado ? "Silencio · " : "", nivel.porcentaje);
    gtk_label_set_text(c->valor, texto);
}

void fallo(Control* c, const char* detalle)
{
    gtk_label_set_text(c->valor, c->escribiendo ? "Error al aplicar" : "No disponible");
    gtk_widget_set_tooltip_text(GTK_WIDGET(c->valor), detalle);
    gtk_widget_set_sensitive(GTK_WIDGET(c->escala), false);
}

void alTerminar(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    auto* caja = GTK_WIDGET(datos);
    auto* c = control(caja);
    auto* proceso = G_SUBPROCESS(origen);
    g_autofree char* salida = nullptr;
    g_autofree char* diagnostico = nullptr;
    g_autoptr(GError) error = nullptr;
    bool ok = g_subprocess_communicate_utf8_finish(proceso, resultado, &salida, &diagnostico, &error)
              && g_subprocess_get_successful(proceso);

    if (c->pendiente < 0) {
        if (!ok) {
            fallo(c, error ? error->message : diagnostico);
        } else if (c->escribiendo) {
            c->leer = true; // Confirmar el nivel real, incluido el redondeo del dispositivo.
        } else if (auto nivel = c->ajuste.interpretar(salida)) {
            c->sincronizando = true;
            gtk_range_set_value(c->escala, nivel->porcentaje);
            c->sincronizando = false;
            mostrar(c, *nivel);
            gtk_widget_set_sensitive(GTK_WIDGET(c->escala), true);
            gtk_widget_set_tooltip_text(GTK_WIDGET(c->valor), nullptr);
        } else {
            fallo(c, "El dispositivo devolvió un nivel desconocido.");
        }
    }
    c->ocupado = false;
    procesar(caja);
    g_object_unref(caja);
}

void procesar(GtkWidget* caja)
{
    auto* c = control(caja);
    if (c->ocupado || c->espera || (c->pendiente < 0 && !c->leer))
        return;
    int nivel = std::exchange(c->pendiente, -1);
    c->escribiendo = nivel >= 0;
    c->leer = false;
    g_autofree char* porcentaje = nivel >= 0 ? g_strdup_printf("%d%%", nivel) : nullptr;
    auto flags = static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE);
    g_autoptr(GSubprocessLauncher) lanzador = g_subprocess_launcher_new(flags);
    g_subprocess_launcher_setenv(lanzador, "LC_ALL", "C", true);
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) proceso = c->ajuste.ejecutar(lanzador, porcentaje, &error);
    if (!proceso) {
        fallo(c, error ? error->message : "No se pudo iniciar el control.");
        return;
    }
    c->ocupado = true;
    g_subprocess_communicate_utf8_async(proceso, nullptr, nullptr, alTerminar, g_object_ref(caja));
}

void alMover(GtkRange* escala, gpointer datos)
{
    auto* caja = GTK_WIDGET(datos);
    auto* c = control(caja);
    if (c->sincronizando)
        return;
    c->pendiente = static_cast<int>(std::lround(gtk_range_get_value(escala)));
    mostrar(c, {c->pendiente});
    if (c->espera)
        return;
    c->espera = g_timeout_add_full(G_PRIORITY_DEFAULT, 90, [](gpointer datos) -> gboolean {
        auto* caja = GTK_WIDGET(datos);
        control(caja)->espera = 0;
        procesar(caja);
        return G_SOURCE_REMOVE;
    }, g_object_ref(caja), g_object_unref);
}

void consultar(GtkWidget* caja, gpointer)
{
    control(caja)->leer = true;
    procesar(caja);
}

} // namespace

GtkWidget* crearDeslizante(const Ajuste& ajuste)
{
    auto* caja = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    auto* fila = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    auto* icono = gtk_image_new_from_icon_name(ajuste.nombreIcono);
    gtk_image_set_pixel_size(GTK_IMAGE(icono), 16);
    gtk_box_append(GTK_BOX(fila), icono);

    auto* titulo = gtk_label_new(ajuste.titulo);
    gtk_widget_set_hexpand(titulo, true);
    gtk_label_set_xalign(GTK_LABEL(titulo), 0);
    auto* valor = gtk_label_new("…");
    gtk_widget_add_css_class(valor, "dim-label");
    gtk_box_append(GTK_BOX(fila), titulo);
    gtk_box_append(GTK_BOX(fila), valor);
    gtk_box_append(GTK_BOX(caja), fila);

    auto* escala = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, ajuste.minimo, 100, 1);
    gtk_scale_set_draw_value(GTK_SCALE(escala), false);
    gtk_accessible_update_property(GTK_ACCESSIBLE(escala), GTK_ACCESSIBLE_PROPERTY_LABEL, ajuste.titulo, -1);
    gtk_widget_set_sensitive(escala, false);
    gtk_box_append(GTK_BOX(caja), escala);
    auto* c = new Control{ajuste, GTK_LABEL(valor), GTK_RANGE(escala)};
    g_object_set_data_full(G_OBJECT(caja), "control", c, [](gpointer p) { delete static_cast<Control*>(p); });
    g_signal_connect_object(escala, "value-changed", G_CALLBACK(alMover), caja, G_CONNECT_DEFAULT);
    g_signal_connect(caja, "map", G_CALLBACK(consultar), nullptr);
    return caja;
}
