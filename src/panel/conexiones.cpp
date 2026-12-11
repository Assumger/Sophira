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

std::string leerWifi(GVariant* objetos, const std::string&)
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

std::string leerBluetooth(GVariant* objetos, const std::string& ruta)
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
        g_autoptr(GVariant) id = g_variant_get_child_value(entrada, 0);
        if (adaptador && ruta == g_variant_get_string(id, nullptr)) {
            hayAdaptador = true;
            encendido |= activado(adaptador, "Powered");
        }
        g_autoptr(GVariant) equipo = g_variant_lookup_value(tipos, "org.bluez.Device1",
                                                           G_VARIANT_TYPE(diccionario));
        const char* alias = nullptr;
        const char* propietario = nullptr;
        if (activado(equipo, "Connected") && g_variant_lookup(equipo, "Adapter", "&o", &propietario) &&
            ruta == propietario && g_variant_lookup(equipo, "Alias", "&s", &alias))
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
    const char* titulo;
    const char* nombre;
    const char* raiz;
    const char* interfaz;
    const char* propiedad;
    const char* icono;
    std::string (*detalle)(GVariant*, const std::string&);
};

constexpr Servicio wifi{"Wi-Fi", "org.freedesktop.NetworkManager", "/org/freedesktop",
    "org.freedesktop.NetworkManager", "WirelessEnabled", "wifi", leerWifi};
constexpr Servicio bluetooth{"Bluetooth", "org.bluez", "/",
    "org.bluez.Adapter1", "Powered", "bluetooth", leerBluetooth};

struct Estado {
    std::string ruta;
    bool activo = false;
    bool disponible = false;
};

Estado leerEstado(const Servicio& servicio, GVariant* objetos)
{
    Estado elegido;
    bool hayWifi = false;
    GVariantIter iter;
    g_variant_iter_init(&iter, objetos);
    while (g_autoptr(GVariant) entrada = g_variant_iter_next_value(&iter)) {
        g_autoptr(GVariant) ruta = g_variant_get_child_value(entrada, 0);
        g_autoptr(GVariant) tipos = g_variant_get_child_value(entrada, 1);
        if (&servicio == &wifi) {
            g_autoptr(GVariant) interfazWifi = g_variant_lookup_value(tipos,
                "org.freedesktop.NetworkManager.Device.Wireless", G_VARIANT_TYPE(diccionario));
            hayWifi |= interfazWifi != nullptr;
        }
        g_autoptr(GVariant) props = g_variant_lookup_value(tipos, servicio.interfaz, G_VARIANT_TYPE(diccionario));
        gboolean activo = false;
        if (!props || !g_variant_lookup(props, servicio.propiedad, "b", &activo))
            continue;
        const char* id = g_variant_get_string(ruta, nullptr);
        if (!elegido.ruta.empty() && elegido.ruta <= id)
            continue;
        bool habilitado = &servicio != &wifi || activado(props, "WirelessHardwareEnabled");
        elegido = {id, habilitado && activo, habilitado};
    }
    if (&servicio == &wifi && !hayWifi)
        return {};
    return elegido;
}

struct Radio {
    const Servicio& servicio;
    GtkWidget* boton;
    GtkImage* imagen;
    GtkLabel* etiquetaEstado;
    GDBusConnection* bus = nullptr;
    GCancellable* sesion = nullptr;
    guint vigilancia = 0;
    guint cambios = 0;
    std::string propietario, detalle, error;
    Estado estado;
    bool leyendo = false, repetir = false, escribiendo = false;
};

void pintar(Radio* radio)
{
    auto* boton = radio->boton;
    const std::string recurso = std::string("/sophira/shell/panel/") + radio->servicio.icono
                                + (radio->estado.activo ? "-activo.svg" : "-apagado.svg");
    auto* imagen = radio->imagen;
    gtk_label_set_text(radio->etiquetaEstado, radio->detalle.c_str());
    const int dibujo = radio->estado.activo ? 2 : 1;
    if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(imagen), "dibujo")) != dibujo) {
        gtk_image_set_from_resource(imagen, recurso.c_str());
        g_object_set_data(G_OBJECT(imagen), "dibujo", GINT_TO_POINTER(dibujo));
    }
    if (radio->estado.activo)
        gtk_widget_add_css_class(boton, "encendido");
    else
        gtk_widget_remove_css_class(boton, "encendido");
    gtk_widget_set_sensitive(boton, radio->estado.disponible && !radio->escribiendo);
    gtk_accessible_update_state(GTK_ACCESSIBLE(boton), GTK_ACCESSIBLE_STATE_CHECKED,
        radio->estado.activo ? GTK_ACCESSIBLE_TRISTATE_TRUE : GTK_ACCESSIBLE_TRISTATE_FALSE, -1);
    std::string ayuda = radio->servicio.titulo;
    ayuda += radio->estado.activo ? " encendido" : " apagado";
    if (!radio->detalle.empty())
        ayuda += " · " + radio->detalle;
    if (!radio->error.empty())
        ayuda += "\n" + radio->error;
    gtk_widget_set_tooltip_text(boton, ayuda.c_str());
}

Radio* vigente(GTask* tarea)
{
    auto* boton = G_OBJECT(g_task_get_source_object(tarea));
    auto* radio = static_cast<Radio*>(g_object_get_data(boton, "radio"));
    return radio->sesion == g_task_get_cancellable(tarea) ? radio : nullptr;
}

void consultar(Radio* radio);

void recibir(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    g_autoptr(GTask) tarea = G_TASK(datos);
    g_autoptr(GError) error = nullptr;
    g_autoptr(GVariant) respuesta = g_dbus_connection_call_finish(G_DBUS_CONNECTION(origen), resultado, &error);
    auto* radio = vigente(tarea);
    if (!radio)
        return;
    radio->leyendo = false;
    if (respuesta) {
        g_autoptr(GVariant) objetos = g_variant_get_child_value(respuesta, 0);
        radio->estado = leerEstado(radio->servicio, objetos);
        radio->detalle = radio->servicio.detalle(objetos, radio->estado.ruta);
    } else {
        radio->estado = {};
        radio->detalle = error->message;
    }
    pintar(radio);
    if (radio->repetir)
        consultar(radio);
}

void consultar(Radio* radio)
{
    if (radio->leyendo || radio->escribiendo) {
        radio->repetir = true;
        return;
    }
    radio->repetir = false;
    radio->leyendo = true;
    g_dbus_connection_call(radio->bus, radio->propietario.c_str(), radio->servicio.raiz,
        "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", nullptr, G_VARIANT_TYPE("(a{oa{sa{sv}}})"),
        G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, radio->sesion, recibir,
        g_task_new(radio->boton, radio->sesion, nullptr, nullptr));
}

void alCambiar(GDBusConnection*, const char*, const char*, const char* interfaz,
               const char* senal, GVariant* argumentos, gpointer datos)
{
    auto* radio = static_cast<Radio*>(datos);
    if (g_str_equal(interfaz, "org.freedesktop.DBus.Properties") && g_str_equal(senal, "PropertiesChanged")) {
        const char* tipo = nullptr;
        g_variant_get_child(argumentos, 0, "&s", &tipo);
        if (!g_str_equal(tipo, radio->servicio.interfaz) &&
            !g_str_equal(tipo, "org.freedesktop.NetworkManager.Device.Wireless") &&
            !g_str_equal(tipo, "org.bluez.Device1"))
            return;
    } else if (!g_str_equal(interfaz, "org.freedesktop.DBus.ObjectManager")) {
        return;
    }
    consultar(radio);
}

void soltar(Radio* radio)
{
    if (radio->sesion)
        g_cancellable_cancel(radio->sesion);
    g_clear_object(&radio->sesion);
    if (radio->cambios)
        g_dbus_connection_signal_unsubscribe(radio->bus, radio->cambios);
    radio->cambios = 0;
    g_clear_object(&radio->bus);
    radio->estado = {};
    radio->leyendo = radio->repetir = radio->escribiendo = false;
    radio->error.clear();
}

void aparece(GDBusConnection* bus, const char*, const char* propietario, gpointer datos)
{
    auto* radio = static_cast<Radio*>(datos);
    soltar(radio);
    radio->bus = G_DBUS_CONNECTION(g_object_ref(bus));
    radio->propietario = propietario;
    radio->sesion = g_cancellable_new();
    radio->cambios = g_dbus_connection_signal_subscribe(bus, propietario, nullptr, nullptr,
        nullptr, nullptr, G_DBUS_SIGNAL_FLAGS_NONE, alCambiar, radio, nullptr);
    consultar(radio);
}

void desaparece(GDBusConnection*, const char*, gpointer datos)
{
    auto* radio = static_cast<Radio*>(datos);
    soltar(radio);
    radio->detalle = "Servicio no disponible";
    pintar(radio);
}

void alEscribir(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    g_autoptr(GTask) tarea = G_TASK(datos);
    g_autoptr(GError) error = nullptr;
    g_autoptr(GVariant) respuesta = g_dbus_connection_call_finish(G_DBUS_CONNECTION(origen), resultado, &error);
    auto* radio = vigente(tarea);
    if (!radio)
        return;
    radio->escribiendo = false;
    if (error) {
        g_dbus_error_strip_remote_error(error);
        radio->error = error->message;
    }
    consultar(radio);
}

void pulsar(GtkButton*, gpointer datos)
{
    auto* radio = static_cast<Radio*>(datos);
    if (!radio->estado.disponible || radio->escribiendo || !radio->bus)
        return;
    radio->error.clear();
    radio->escribiendo = true;
    pintar(radio);
    g_dbus_connection_call(radio->bus, radio->propietario.c_str(), radio->estado.ruta.c_str(),
        "org.freedesktop.DBus.Properties", "Set", g_variant_new("(ssv)", radio->servicio.interfaz,
        radio->servicio.propiedad, g_variant_new_boolean(!radio->estado.activo)), G_VARIANT_TYPE_UNIT,
        G_DBUS_CALL_FLAGS_ALLOW_INTERACTIVE_AUTHORIZATION, 15000, radio->sesion, alEscribir,
        g_task_new(radio->boton, radio->sesion, nullptr, nullptr));
}

GtkWidget* crearBoton(const Servicio& servicio)
{
    auto* boton = GTK_WIDGET(g_object_new(GTK_TYPE_BUTTON, "accessible-role", GTK_ACCESSIBLE_ROLE_SWITCH, nullptr));
    auto* fila = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7));
    auto* imagen = GTK_IMAGE(gtk_image_new());
    gtk_image_set_pixel_size(imagen, 20);

    auto* textos = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 2));
    gtk_widget_set_valign(GTK_WIDGET(textos), GTK_ALIGN_CENTER);

    auto* titulo = GTK_LABEL(gtk_label_new(servicio.titulo));
    gtk_label_set_xalign(titulo, 0);
    gtk_widget_add_css_class(GTK_WIDGET(titulo), "nombreConexion");

    auto* etiquetaEstado = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_xalign(etiquetaEstado, 0);
    gtk_label_set_ellipsize(etiquetaEstado, PANGO_ELLIPSIZE_END);
    gtk_label_set_width_chars(etiquetaEstado, 10);
    gtk_label_set_max_width_chars(etiquetaEstado, 10);
    gtk_widget_add_css_class(GTK_WIDGET(etiquetaEstado), "estadoConexion");

    gtk_box_append(textos, GTK_WIDGET(titulo));
    gtk_box_append(textos, GTK_WIDGET(etiquetaEstado));
    gtk_box_append(fila, GTK_WIDGET(imagen));
    gtk_box_append(fila, GTK_WIDGET(textos));
    gtk_button_set_child(GTK_BUTTON(boton), GTK_WIDGET(fila));

    gtk_accessible_update_property(GTK_ACCESSIBLE(boton), GTK_ACCESSIBLE_PROPERTY_LABEL, servicio.titulo, -1);
    gtk_widget_add_css_class(boton, "radio");
    auto* radio = new Radio{servicio, boton, imagen, etiquetaEstado};
    g_object_set_data_full(G_OBJECT(boton), "radio", radio, [](gpointer p) { delete static_cast<Radio*>(p); });
    radio->detalle = "Consultando…";
    pintar(radio);
    g_signal_connect(boton, "clicked", G_CALLBACK(pulsar), radio);
    g_signal_connect(boton, "map", G_CALLBACK(+[](GtkWidget*, Radio* r) {
        r->vigilancia = g_bus_watch_name(G_BUS_TYPE_SYSTEM, r->servicio.nombre, G_BUS_NAME_WATCHER_FLAGS_NONE,
            aparece, desaparece, r, nullptr);
    }), radio);
    g_signal_connect(boton, "unmap", G_CALLBACK(+[](GtkWidget*, Radio* r) {
        g_bus_unwatch_name(r->vigilancia);
        soltar(r);
        r->detalle = "Consultando…";
        pintar(r);
    }), radio);
    return boton;
}
void actualizarIconoWifi(GDBusProxy* gestor, GtkImage* imagen)
{
    g_autoptr(GVariant) radio =
        g_dbus_proxy_get_cached_property(gestor, "WirelessEnabled");
    g_autoptr(GVariant) equipo =
        g_dbus_proxy_get_cached_property(gestor, "WirelessHardwareEnabled");
    g_autoptr(GVariant) tipo =
        g_dbus_proxy_get_cached_property(gestor, "PrimaryConnectionType");

    const char* icono = "network-wireless-disabled-symbolic";
    const char* ayuda = "Wi-Fi no disponible";

    if (radio && equipo) {
        if (!g_variant_get_boolean(radio) || !g_variant_get_boolean(equipo)) {
            ayuda = "Wi-Fi apagado";
        } else if (tipo && g_str_equal(g_variant_get_string(tipo, nullptr),
                                       "802-11-wireless")) {
            icono = "network-wireless-symbolic";
            ayuda = "Conexión principal por Wi-Fi";
        } else {
            icono = "network-wireless-offline-symbolic";
            ayuda = "Wi-Fi encendido · fuera de la conexión principal";
        }
    }

    gtk_image_set_from_icon_name(imagen, icono);
    gtk_widget_set_tooltip_text(GTK_WIDGET(imagen), ayuda);
    gtk_accessible_update_property(GTK_ACCESSIBLE(imagen),
        GTK_ACCESSIBLE_PROPERTY_LABEL, ayuda, -1);
}
} // namespace

GtkWidget* crearPaginaConexiones()
{
    auto* caja = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_set_homogeneous(GTK_BOX(caja), true);
    gtk_widget_set_valign(caja, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(caja), crearBoton(wifi));
    gtk_box_append(GTK_BOX(caja), crearBoton(bluetooth));
    return caja;
}
GtkWidget* crearIndicadorWifi()
{
    auto* imagen = gtk_image_new_from_icon_name("network-wireless-disabled-symbolic");
    gtk_image_set_pixel_size(GTK_IMAGE(imagen), 14);
    gtk_widget_set_margin_start(imagen, 7);
    gtk_widget_set_margin_end(imagen, 5);
    gtk_widget_set_tooltip_text(imagen, "Consultando Wi-Fi…");

    g_dbus_proxy_new_for_bus(
        G_BUS_TYPE_SYSTEM, G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START, nullptr,
        wifi.nombre, "/org/freedesktop/NetworkManager", wifi.interfaz, nullptr,
        +[](GObject*, GAsyncResult* resultado, gpointer datos) {
            g_autoptr(GtkImage) imagen = GTK_IMAGE(datos);
            g_autoptr(GError) error = nullptr;
            auto* gestor = g_dbus_proxy_new_for_bus_finish(resultado, &error);
            if (!gestor) {
                gtk_widget_set_tooltip_text(GTK_WIDGET(imagen), "Wi-Fi no disponible");
                return;
            }

            g_object_set_data_full(G_OBJECT(imagen), "gestorWifi", gestor, g_object_unref);
            g_signal_connect_object(gestor, "g-properties-changed",
                G_CALLBACK(+[](GDBusProxy* gestor, GVariant*, const char* const*,
                               GtkImage* imagen) {
                    actualizarIconoWifi(gestor, imagen);
                }), imagen, G_CONNECT_DEFAULT);

            actualizarIconoWifi(gestor, imagen);
        }, g_object_ref(imagen));

    return imagen;
}