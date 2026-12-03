#include "bateria.hpp"

#include <gio/gio.h>
#include <algorithm>

namespace {

enum class AvisoDescarga { Ninguno, Bajo, Critico };
struct EstadoIcono {
    double porcentaje = 0;
    bool cargando = false;
    AvisoDescarga descarga = AvisoDescarga::Ninguno;
    bool avisoCompleta = false;
};

void dibujarBateria(GtkDrawingArea* area, cairo_t* cr, int ancho, int alto, gpointer datos)
{
    const auto* estado = static_cast<const EstadoIcono*>(datos);
    GdkRGBA color;
    gtk_widget_get_color(GTK_WIDGET(area), &color);
    gdk_cairo_set_source_rgba(cr, &color);

    // Geometría en píxeles lógicos. GTK se encarga de la escala de la pantalla.
    cairo_translate(cr, (ancho - 22) / 2, (alto - 14) / 2);
    cairo_set_line_width(cr, 1.5);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_rectangle(cr, 1.25, 2.25, 17.5, 9.5);
    cairo_stroke(cr);
    cairo_rectangle(cr, 20, 5, 2, 4);
    cairo_fill(cr);

    if (estado->cargando) {
        cairo_move_to(cr, 11.8, 3.4);
        cairo_line_to(cr, 7.4, 7.4);
        cairo_line_to(cr, 9.8, 7.4);
        cairo_line_to(cr, 8.5, 10.6);
        cairo_line_to(cr, 13.0, 6.3);
        cairo_line_to(cr, 10.6, 6.3);
        cairo_close_path(cr);
    } else {
        const double nivel = std::clamp(estado->porcentaje, 0.0, 100.0) / 100.0;
        cairo_rectangle(cr, 3, 4, 14 * nivel, 6);
    }
    cairo_fill(cr);
}

const char* describirEstado(guint estado)
{
    switch (estado) {
    case 1: return "Cargando";
    case 2: return "Descargando";
    case 3: return "Batería vacía";
    case 4: return "Carga completa";
    case 5: return "Carga pendiente";
    case 6: return "Descarga pendiente";
    default: return "Estado desconocido";
    }
}

void notificar(const char* urgencia, const char* titulo, const char* mensaje)
{
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSubprocess) proceso = g_subprocess_new(
        G_SUBPROCESS_FLAGS_NONE, &error,
        "notify-send", "-a", "Nyanix Shell", "-u", urgencia, titulo, mensaje, nullptr
    );

    if (!proceso)
        g_warning("No se pudo enviar el aviso de batería: %s", error->message);
}

void revisarAvisos(EstadoIcono& bateria, guint estado)
{
    if (estado == 2) { // Descargando
        if (bateria.porcentaje < 100)
            bateria.avisoCompleta = false;

        if (bateria.porcentaje <= 10 && bateria.descarga != AvisoDescarga::Critico) {
            notificar("critical", "Batería crítica", "Conecta el cargador pero en fa.");
            bateria.descarga = AvisoDescarga::Critico;
        } else if (bateria.porcentaje <= 20 && bateria.descarga == AvisoDescarga::Ninguno) {
            notificar("normal", "Batería baja", "Queda un 20% o menos de batería.");
            bateria.descarga = AvisoDescarga::Bajo;
        }
    } else if (estado == 1 || estado == 4 || estado == 5) { // Cargando, llena o carga pendiente
        bateria.descarga = AvisoDescarga::Ninguno;
        if (bateria.porcentaje >= 100 && !bateria.avisoCompleta) {
            notificar("normal", "Batería cargada", "La batería ha alcanzado el 100% yupi");
            bateria.avisoCompleta = true;
        }
    }
}

void actualizarBateria(GDBusProxy* dispositivo, GtkWidget* grupo)
{
    g_autoptr(GVariant) presente = g_dbus_proxy_get_cached_property(dispositivo, "IsPresent");
    g_autoptr(GVariant) tipo = g_dbus_proxy_get_cached_property(dispositivo, "Type");
    g_autoptr(GVariant) porcentaje = g_dbus_proxy_get_cached_property(dispositivo, "Percentage");
    constexpr guint tipoBateria = 2;
    if (!presente || !g_variant_get_boolean(presente) || !tipo ||
        g_variant_get_uint32(tipo) != tipoBateria || !porcentaje) {
        gtk_widget_set_visible(grupo, false);
        return;
    }

    auto* icono = gtk_widget_get_first_child(grupo);
    auto* etiqueta = GTK_LABEL(gtk_widget_get_last_child(grupo));
    auto* dibujo = static_cast<EstadoIcono*>(g_object_get_data(G_OBJECT(icono), "estado-icono"));
    g_autoptr(GVariant) estado = g_dbus_proxy_get_cached_property(dispositivo, "State");
    const guint carga = estado ? g_variant_get_uint32(estado) : 0;
    dibujo->porcentaje = g_variant_get_double(porcentaje);
    dibujo->cargando = carga == 1;
    revisarAvisos(*dibujo, carga);
    gtk_widget_queue_draw(icono);

    g_autofree char* texto = g_strdup_printf("%.0f%%", dibujo->porcentaje);
    gtk_label_set_text(etiqueta, texto);
    gtk_widget_set_tooltip_text(grupo, describirEstado(carga));
    gtk_widget_set_visible(grupo, true);
}

void alCambiarPropiedades(GDBusProxy* dispositivo, GVariant*, const gchar* const*, gpointer datos)
{
    actualizarBateria(dispositivo, GTK_WIDGET(datos));
}

void alConectar(GObject*, GAsyncResult* resultado, gpointer datos)
{
    g_autoptr(GtkWidget) grupo = GTK_WIDGET(datos);
    g_autoptr(GError) error = nullptr;
    GDBusProxy* dispositivo = g_dbus_proxy_new_for_bus_finish(resultado, &error);
    if (!dispositivo) {
        g_warning("No pude consultar la batería: %s", error->message);
        return;
    }

    g_object_set_data_full(G_OBJECT(grupo), "dispositivo-upower", dispositivo, g_object_unref);
    g_signal_connect_object(dispositivo, "g-properties-changed",
                            G_CALLBACK(alCambiarPropiedades), grupo, G_CONNECT_DEFAULT);
    actualizarBateria(dispositivo, grupo);
}

} // namespace

GtkWidget* crearIndicadorBateria()
{
    auto* grupo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    auto* icono = gtk_drawing_area_new();
    auto* dibujo = new EstadoIcono{};
    g_object_set_data_full(G_OBJECT(icono), "estado-icono", dibujo,
                           [](gpointer datos) { delete static_cast<EstadoIcono*>(datos); });
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(icono), 22);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(icono), 14);
    gtk_widget_set_valign(icono, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(icono), dibujarBateria, dibujo, nullptr);
    gtk_box_append(GTK_BOX(grupo), icono);
    gtk_box_append(GTK_BOX(grupo), gtk_label_new(nullptr));
    gtk_widget_set_visible(grupo, false);

    g_dbus_proxy_new_for_bus(G_BUS_TYPE_SYSTEM, G_DBUS_PROXY_FLAGS_GET_INVALIDATED_PROPERTIES,
                             nullptr, "org.freedesktop.UPower",
                             "/org/freedesktop/UPower/devices/DisplayDevice",
                             "org.freedesktop.UPower.Device", nullptr, alConectar, g_object_ref(grupo));
    return grupo;
}
