#include "bateria.hpp"

#include <gio/gio.h>

namespace {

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

void actualizarBateria(GDBusProxy* dispositivo, GtkLabel* etiqueta)
{
    g_autoptr(GVariant) presente = g_dbus_proxy_get_cached_property(dispositivo, "IsPresent");
    g_autoptr(GVariant) tipo = g_dbus_proxy_get_cached_property(dispositivo, "Type");
    g_autoptr(GVariant) porcentaje = g_dbus_proxy_get_cached_property(dispositivo, "Percentage");

    constexpr guint tipoBateria = 2;
    if (!presente || !g_variant_get_boolean(presente) || !tipo ||
        g_variant_get_uint32(tipo) != tipoBateria || !porcentaje) {
        gtk_widget_set_visible(GTK_WIDGET(etiqueta), false);
        return;
    }

    g_autofree char* texto = g_strdup_printf("Bat %.0f%%", g_variant_get_double(porcentaje));
    g_autoptr(GVariant) estado = g_dbus_proxy_get_cached_property(dispositivo, "State");
    gtk_label_set_text(etiqueta, texto);
    gtk_widget_set_tooltip_text(GTK_WIDGET(etiqueta),
                                describirEstado(estado ? g_variant_get_uint32(estado) : 0));
    gtk_widget_set_visible(GTK_WIDGET(etiqueta), true);
}

void alCambiarPropiedades(GDBusProxy* dispositivo, GVariant*, const gchar* const*, gpointer datos)
{
    actualizarBateria(dispositivo, GTK_LABEL(datos));
}

void alConectar(GObject*, GAsyncResult* resultado, gpointer datos)
{
    g_autoptr(GtkLabel) etiqueta = GTK_LABEL(datos);
    g_autoptr(GError) error = nullptr;
    GDBusProxy* dispositivo = g_dbus_proxy_new_for_bus_finish(resultado, &error);
    if (!dispositivo) {
        g_warning("No pude consultar la batería: %s", error->message);
        return;
    }

    g_object_set_data_full(G_OBJECT(etiqueta), "dispositivo-upower", dispositivo, g_object_unref);
    g_signal_connect_object(dispositivo, "g-properties-changed",
                            G_CALLBACK(alCambiarPropiedades), etiqueta, G_CONNECT_DEFAULT);
    actualizarBateria(dispositivo, etiqueta);
}

} // namespace

GtkWidget* crearIndicadorBateria()
{
    auto* etiqueta = gtk_label_new(nullptr);
    gtk_widget_set_visible(etiqueta, false);
    g_dbus_proxy_new_for_bus(G_BUS_TYPE_SYSTEM, G_DBUS_PROXY_FLAGS_GET_INVALIDATED_PROPERTIES,
                             nullptr, "org.freedesktop.UPower",
                             "/org/freedesktop/UPower/devices/DisplayDevice",
                             "org.freedesktop.UPower.Device", nullptr,
                             alConectar, g_object_ref(etiqueta));
    return etiqueta;
}
