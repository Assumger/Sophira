#include "conexiones.hpp"

#include <string>
#include <vector>
#include <algorithm>

namespace {

constexpr auto diccionario = "a{sv}";
constexpr auto interfaces = "a{sa{sv}}";

bool activado(GVariant* propiedades, const char* nombre)
{
    gboolean valor = false;
    return propiedades && g_variant_lookup(propiedades, nombre, "b", &valor) && valor;
}

std::string leerWifi(GVariant* objetos)
{
    constexpr auto nm = "org.freedesktop.NetworkManager";
    g_autoptr(GVariant) raiz = g_variant_lookup_value(objetos, "/org/freedesktop/NetworkManager",
                                                      G_VARIANT_TYPE(interfaces));
    if (!raiz)
        return "No disponible";
    g_autoptr(GVariant) gestor = g_variant_lookup_value(raiz, nm, G_VARIANT_TYPE(diccionario));
    if (!gestor)
        return "No disponible";
    if (!activado(gestor, "WirelessEnabled") || !activado(gestor, "WirelessHardwareEnabled"))
        return "Desactivado";

    bool hayAdaptador = false;
    GVariantIter iter;
    g_variant_iter_init(&iter, objetos);
    while (g_autoptr(GVariant) entrada = g_variant_iter_next_value(&iter)) {
        g_autoptr(GVariant) tipos = g_variant_get_child_value(entrada, 1);
        g_autoptr(GVariant) wifi = g_variant_lookup_value(tipos,
            "org.freedesktop.NetworkManager.Device.Wireless", G_VARIANT_TYPE(diccionario));
        if (!wifi)
            continue;
        hayAdaptador = true;
        const char* ruta = nullptr;
        if (!g_variant_lookup(wifi, "ActiveAccessPoint", "&o", &ruta) || g_str_equal(ruta, "/"))
            continue;
        g_autoptr(GVariant) ap = g_variant_lookup_value(objetos, ruta, G_VARIANT_TYPE(interfaces));
        if (!ap)
            continue;
        g_autoptr(GVariant) props = g_variant_lookup_value(ap,
            "org.freedesktop.NetworkManager.AccessPoint", G_VARIANT_TYPE(diccionario));
        g_autoptr(GVariant) ssid = props ? g_variant_lookup_value(props, "Ssid", G_VARIANT_TYPE("ay")) : nullptr;
        if (!ssid)
            return "Red conectada";
        gsize n = 0;
        auto* bytes = static_cast<const char*>(g_variant_get_fixed_array(ssid, &n, 1));
        if (!n)
            return "Red oculta";
        g_autofree char* texto = g_utf8_make_valid(bytes, n);
        return texto;
    }
    return hayAdaptador ? "Sin conexión" : "Sin adaptador";
}

std::string leerBluetooth(GVariant* objetos)
{
    bool hayAdaptador = false;
    bool encendido = false;
    std::vector<std::string> conectados;
    GVariantIter iter;
    g_variant_iter_init(&iter, objetos);
    while (g_autoptr(GVariant) entrada = g_variant_iter_next_value(&iter)) {
        g_autoptr(GVariant) tipos = g_variant_get_child_value(entrada, 1);
        g_autoptr(GVariant) adaptador = g_variant_lookup_value(tipos, "org.bluez.Adapter1",
                                                              G_VARIANT_TYPE(diccionario));
        if (adaptador) {
            hayAdaptador = true;
            encendido |= activado(adaptador, "Powered");
        }
        g_autoptr(GVariant) equipo = g_variant_lookup_value(tipos, "org.bluez.Device1",
                                                           G_VARIANT_TYPE(diccionario));
        const char* alias = nullptr;
        if (activado(equipo, "Connected") && g_variant_lookup(equipo, "Alias", "&s", &alias))
            conectados.emplace_back(alias);
    }
    if (!hayAdaptador)
        return "Sin adaptador";
    if (!encendido)
        return "Desactivado";
    if (conectados.empty())
        return "Activo · sin dispositivos";
    std::sort(conectados.begin(), conectados.end());
    std::string texto;
    for (const auto& nombre : conectados) {
        if (!texto.empty())
            texto += ", ";
        texto += nombre;
    }
    return texto;
}

struct Servicio {
    const char* nombre;
    const char* ruta;
    std::string (*leer)(GVariant*);
};

Servicio wifi{"org.freedesktop.NetworkManager", "/org/freedesktop", leerWifi};
Servicio bluetooth{"org.bluez", "/", leerBluetooth};

void recibir(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    auto* etiqueta = GTK_LABEL(datos);
    g_autoptr(GVariant) respuesta = g_dbus_connection_call_finish(G_DBUS_CONNECTION(origen), resultado, nullptr);
    auto* servicio = static_cast<const Servicio*>(g_object_get_data(G_OBJECT(etiqueta), "servicio"));
    std::string texto = "No disponible";
    if (respuesta) {
        g_autoptr(GVariant) objetos = g_variant_get_child_value(respuesta, 0);
        texto = servicio->leer(objetos);
    }
    gtk_label_set_text(etiqueta, texto.c_str());
    gtk_widget_set_tooltip_text(GTK_WIDGET(etiqueta), texto.c_str());
    g_object_set_data(G_OBJECT(etiqueta), "consultando", nullptr);
    g_object_unref(etiqueta);
}

void alTenerBus(GObject*, GAsyncResult* resultado, gpointer datos)
{
    auto* etiqueta = GTK_LABEL(datos);
    g_autoptr(GDBusConnection) bus = g_bus_get_finish(resultado, nullptr);
    if (!bus) {
        gtk_label_set_text(etiqueta, "Bus del sistema no disponible");
        g_object_set_data(G_OBJECT(etiqueta), "consultando", nullptr);
        g_object_unref(etiqueta);
        return;
    }
    auto* servicio = static_cast<const Servicio*>(g_object_get_data(G_OBJECT(etiqueta), "servicio"));
    g_dbus_connection_call(bus, servicio->nombre, servicio->ruta, "org.freedesktop.DBus.ObjectManager",
        "GetManagedObjects", nullptr, G_VARIANT_TYPE("(a{oa{sa{sv}}})"), G_DBUS_CALL_FLAGS_NO_AUTO_START,
        1800, nullptr, recibir, etiqueta);
}

void consultar(GtkWidget* etiqueta, gpointer)
{
    if (g_object_get_data(G_OBJECT(etiqueta), "consultando"))
        return;
    g_object_set_data(G_OBJECT(etiqueta), "consultando", GINT_TO_POINTER(1));
    g_bus_get(G_BUS_TYPE_SYSTEM, nullptr, alTenerBus, g_object_ref(etiqueta));
}

void agregarEstado(GtkBox* caja, GtkWidget* actualizar, const char* titulo, Servicio& servicio)
{
    auto* encabezado = gtk_label_new(titulo);
    gtk_label_set_xalign(GTK_LABEL(encabezado), 0);
    gtk_box_append(caja, encabezado);
    auto* valor = gtk_label_new("Consultando…");
    gtk_label_set_xalign(GTK_LABEL(valor), 0);
    gtk_label_set_max_width_chars(GTK_LABEL(valor), 28);
    gtk_label_set_ellipsize(GTK_LABEL(valor), PANGO_ELLIPSIZE_END);
    gtk_widget_add_css_class(valor, "dim-label");
    gtk_box_append(caja, valor);
    g_object_set_data(G_OBJECT(valor), "servicio", &servicio);
    g_signal_connect(valor, "map", G_CALLBACK(consultar), nullptr);
    g_signal_connect_object(actualizar, "clicked", G_CALLBACK(consultar), valor, G_CONNECT_SWAPPED);
}

} // namespace

GtkWidget* crearPaginaConexiones()
{
    auto* caja = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 8));
    gtk_widget_set_valign(GTK_WIDGET(caja), GTK_ALIGN_CENTER);
    auto* actualizar = gtk_button_new_with_label("Actualizar");
    agregarEstado(caja, actualizar, "Wi-Fi", wifi);
    gtk_box_append(caja, gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    agregarEstado(caja, actualizar, "Bluetooth", bluetooth);
    gtk_widget_set_halign(actualizar, GTK_ALIGN_START);
    gtk_box_append(caja, actualizar);
    return GTK_WIDGET(caja);
}
