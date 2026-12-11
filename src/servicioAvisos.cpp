#include "servicioAvisos.hpp"
#include "aviso.hpp"
#include <gio/gdesktopappinfo.h>
#include "protocolo-avisos.h"
#include <algorithm>
#include <list>
#include <map>
#include <memory>
#include <string>

namespace {
struct EntradaHistorial {
    guint64 clave;
    std::string aplicacion, titulo, mensaje;
    gint64 instante;
    bool critica, leida;
    std::unique_ptr<GIcon, decltype(&g_object_unref)> icono;
};

GIcon* copiarIconoHistorial(GIcon* icono)
{
    if (!icono)
        return nullptr;

    constexpr int lado = 64;
    if (GDK_IS_PIXBUF(icono)) {
        auto* imagen = GDK_PIXBUF(icono);
        int ancho = gdk_pixbuf_get_width(imagen);
        int alto = gdk_pixbuf_get_height(imagen);
        double escala = std::min(1.0, double(lado) / std::max(ancho, alto));

        return G_ICON(gdk_pixbuf_scale_simple(imagen,
            std::max(1, int(ancho * escala)), std::max(1, int(alto * escala)),
            GDK_INTERP_BILINEAR));
    }

    if (G_IS_FILE_ICON(icono)) {
        GFile* archivo = g_file_icon_get_file(G_FILE_ICON(icono));
        g_autofree char* ruta = g_file_get_path(archivo);
        if (ruta) {
            auto* imagen = gdk_pixbuf_new_from_file_at_scale(ruta, lado, lado, true, nullptr);
            if (imagen)
                return G_ICON(imagen);
        }
    }

    return G_ICON(g_object_ref(icono));
}

struct HistorialAvisos {
    std::list<EntradaHistorial> entradas;
    bool abierto = false;

    void guardar(guint64 clave, const char* aplicacion, const char* titulo,
                 const char* mensaje, GIcon* icono, bool critica, bool transitorio)
    {
        entradas.remove_if([clave](const auto& entrada) { return entrada.clave == clave; });
        if (transitorio)
            return;

        entradas.push_front({clave, aplicacion, titulo, mensaje, g_get_real_time(),
                             critica, abierto, {copiarIconoHistorial(icono), g_object_unref}});
        if (entradas.size() > 15)
            entradas.pop_back();
    }

    void cambiarAbierto(bool valor)
    {
        abierto = valor;
        if (abierto) {
            for (auto& entrada : entradas)
                entrada.leida = true;
        }
    }

    bool haySinLeer() const
    {
        return std::any_of(entradas.begin(), entradas.end(),
                           [](const auto& entrada) { return !entrada.leida; });
    }
};

GtkWidget* crearFilaHistorial(const EntradaHistorial& entrada)
{
    auto* fila = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(fila, "filaHistorial");

    if (entrada.icono) {
        auto* imagen = gtk_image_new_from_gicon(entrada.icono.get());
        gtk_image_set_pixel_size(GTK_IMAGE(imagen), 28);
        gtk_widget_set_valign(imagen, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(fila), imagen);
    }

    auto* textos = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 3));
    gtk_widget_set_hexpand(GTK_WIDGET(textos), true);
    gtk_box_append(GTK_BOX(fila), GTK_WIDGET(textos));

    auto agregarTexto = [textos](const std::string& texto, const char* clase) {
        if (texto.empty())
            return;

        auto* etiqueta = GTK_LABEL(gtk_label_new(texto.c_str()));
        gtk_label_set_xalign(etiqueta, 0);
        gtk_label_set_wrap(etiqueta, true);
        gtk_label_set_wrap_mode(etiqueta, PANGO_WRAP_WORD_CHAR);
        gtk_label_set_max_width_chars(etiqueta, 38);
        gtk_widget_add_css_class(GTK_WIDGET(etiqueta), clase);
        gtk_box_append(textos, GTK_WIDGET(etiqueta));
    };

    g_autoptr(GDateTime) fecha =
        g_date_time_new_from_unix_local(entrada.instante / G_USEC_PER_SEC);
    g_autofree char* hora = g_date_time_format(fecha, "%H:%M");

    auto* cabecera = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));

    if (!entrada.titulo.empty()) {
        auto* titulo = GTK_LABEL(gtk_label_new(entrada.titulo.c_str()));
        gtk_label_set_xalign(titulo, 0);
        gtk_label_set_wrap(titulo, true);
        gtk_label_set_wrap_mode(titulo, PANGO_WRAP_WORD_CHAR);
        gtk_label_set_max_width_chars(titulo, 38);
        gtk_widget_add_css_class(GTK_WIDGET(titulo), "tituloHistorial");
        gtk_box_append(cabecera, GTK_WIDGET(titulo));
    }

    auto* etiquetaHora = gtk_label_new(hora);
    gtk_widget_set_valign(etiquetaHora, GTK_ALIGN_START);
    gtk_widget_add_css_class(etiquetaHora, "detalleHistorial");
    gtk_box_append(cabecera, etiquetaHora);
    gtk_box_append(textos, GTK_WIDGET(cabecera));

    agregarTexto(entrada.mensaje, "mensajeHistorial");
    return fila;
}
struct GrupoHistorial {
    GtkExpander* desplegable;
    GtkImage* icono;
    GtkLabel* contador;
    GtkBox* avisos;
    unsigned cantidad = 0;
};

GrupoHistorial crearGrupoHistorial(const std::string& aplicacion)
{
    auto* desplegable = GTK_EXPANDER(gtk_expander_new(nullptr));
    gtk_widget_add_css_class(GTK_WIDGET(desplegable), "grupoHistorial");

    auto* cabecera = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    auto* icono = GTK_IMAGE(gtk_image_new());
    gtk_image_set_pixel_size(icono, 18);
    gtk_box_append(cabecera, GTK_WIDGET(icono));

    const char* nombre = aplicacion.empty() ? "Sin aplicación" : aplicacion.c_str();
    auto* etiqueta = GTK_LABEL(gtk_label_new(nombre));
    gtk_label_set_ellipsize(etiqueta, PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(etiqueta, 24);
    gtk_widget_add_css_class(GTK_WIDGET(etiqueta), "nombreGrupo");
    gtk_box_append(cabecera, GTK_WIDGET(etiqueta));

    auto* contador = GTK_LABEL(gtk_label_new(nullptr));
    gtk_widget_add_css_class(GTK_WIDGET(contador), "contadorGrupo");
    gtk_box_append(cabecera, GTK_WIDGET(contador));
    gtk_expander_set_label_widget(desplegable, GTK_WIDGET(cabecera));

    auto* avisos = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 4));
    gtk_expander_set_child(desplegable, GTK_WIDGET(avisos));

    return {desplegable, icono, contador, avisos};
}

struct PanelHistorial {
    HistorialAvisos& historial;
    GtkLabel* totalAvisos = GTK_LABEL(gtk_label_new(nullptr));
    GtkWidget* boton = gtk_menu_button_new();
    GtkWidget* panel = gtk_popover_new();
    GtkWidget* punto = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkBox* lista = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 6));
    GtkWidget* vaciar = gtk_button_new_with_label("Vaciar historial");
    GtkWidget* vacio = gtk_label_new("No hay notificaciones");
    std::map<std::string, GrupoHistorial> grupos;

    explicit PanelHistorial(HistorialAvisos& historial) : historial(historial)
    {
        g_object_ref_sink(boton);
        gtk_widget_add_css_class(boton, "campanaAvisos");
        gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(boton), false);

        auto* capas = GTK_OVERLAY(gtk_overlay_new());
        auto* icono = gtk_image_new_from_icon_name("preferences-system-notifications-symbolic");
        gtk_image_set_pixel_size(GTK_IMAGE(icono), 16);
        gtk_widget_set_size_request(GTK_WIDGET(capas), 20, 18);
        gtk_widget_set_halign(GTK_WIDGET(capas), GTK_ALIGN_CENTER);
        gtk_widget_set_valign(GTK_WIDGET(capas), GTK_ALIGN_CENTER);
        gtk_overlay_set_child(capas, icono);

        gtk_widget_add_css_class(punto, "puntoAvisos");
        gtk_widget_set_halign(punto, GTK_ALIGN_END);
        gtk_widget_set_valign(punto, GTK_ALIGN_START);
        gtk_widget_set_can_target(punto, false);
        gtk_overlay_add_overlay(capas, punto);
        gtk_menu_button_set_child(GTK_MENU_BUTTON(boton), GTK_WIDGET(capas));

        gtk_popover_set_has_arrow(GTK_POPOVER(panel), false);
        gtk_widget_add_css_class(panel, "panel-sophira");
        gtk_widget_add_css_class(panel, "panelHistorial");
        gtk_menu_button_set_popover(GTK_MENU_BUTTON(boton), panel);

        auto* contenido = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
        auto* cabecera = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
        auto* silenciar = GTK_TOGGLE_BUTTON(gtk_toggle_button_new());

        auto montarAccion = [](GtkButton* boton, const char* nombreIcono,
                               GtkLabel* titulo, const char* detalle) {
            auto* fila = GTK_CENTER_BOX(gtk_center_box_new());
            auto* icono = gtk_image_new_from_icon_name(nombreIcono);
            auto* textos = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 2));
            auto* subtitulo = GTK_LABEL(gtk_label_new(detalle));

            gtk_widget_set_valign(GTK_WIDGET(textos), GTK_ALIGN_CENTER);
            gtk_label_set_xalign(titulo, 0.5f);
            gtk_label_set_xalign(subtitulo, 0.5f);
            gtk_widget_add_css_class(GTK_WIDGET(titulo), "tituloAccion");
            gtk_widget_add_css_class(GTK_WIDGET(subtitulo), "detalleAccion");
            gtk_box_append(textos, GTK_WIDGET(titulo));
            gtk_box_append(textos, GTK_WIDGET(subtitulo));
            gtk_center_box_set_start_widget(fila, icono);
            gtk_center_box_set_center_widget(fila, GTK_WIDGET(textos));
            gtk_button_set_child(boton, GTK_WIDGET(fila));
            gtk_widget_add_css_class(GTK_WIDGET(boton), "accionHistorial");
        };

        montarAccion(GTK_BUTTON(silenciar), "list-remove-symbolic",
                     GTK_LABEL(gtk_label_new("No molestar")), "Silenciar avisos");
        montarAccion(GTK_BUTTON(vaciar), "user-trash-symbolic",
                     totalAvisos, "Vaciar todo");

        gtk_widget_set_hexpand(GTK_WIDGET(silenciar), true);
        gtk_widget_set_hexpand(vaciar, true);
        gtk_box_append(cabecera, GTK_WIDGET(silenciar));
        gtk_box_append(cabecera, vaciar);

        gtk_actionable_set_action_name(GTK_ACTIONABLE(silenciar), "app.noMolestar");
        gtk_box_append(contenido, GTK_WIDGET(cabecera));

        auto* desplazamiento = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
        gtk_scrolled_window_set_policy(desplazamiento, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
        gtk_scrolled_window_set_min_content_width(desplazamiento, 300);
        gtk_scrolled_window_set_max_content_height(desplazamiento, 320);
        gtk_scrolled_window_set_propagate_natural_height(desplazamiento, true);
        gtk_widget_add_css_class(vacio, "historialVacio");
        gtk_box_append(lista, vacio);
        gtk_scrolled_window_set_child(desplazamiento, GTK_WIDGET(lista));
        gtk_box_append(contenido, GTK_WIDGET(desplazamiento));
        gtk_popover_set_child(GTK_POPOVER(panel), GTK_WIDGET(contenido));

        auto alCambiarPanel = +[](GtkWidget* panel, gpointer datos) {
            auto& vista = *static_cast<PanelHistorial*>(datos);
            vista.historial.cambiarAbierto(gtk_widget_get_mapped(panel));
            vista.actualizar();
        };

        g_signal_connect_after(panel, "map", G_CALLBACK(alCambiarPanel), this);
        g_signal_connect_after(panel, "unmap", G_CALLBACK(alCambiarPanel), this);
        g_signal_connect(vaciar, "clicked", G_CALLBACK(+[](GtkButton*, gpointer datos) {
            auto& vista = *static_cast<PanelHistorial*>(datos);
            vista.historial.entradas.clear();
            vista.actualizar();
        }), this);

        actualizar();
    }

    ~PanelHistorial()
    {
        g_signal_handlers_disconnect_by_data(panel, this);
        g_signal_handlers_disconnect_by_data(vaciar, this);
        g_object_unref(boton);
    }

    void actualizar()
    {
        const bool pendientes = historial.haySinLeer();
        const char* nombre = pendientes
            ? "Notificaciones sin leer" : "Notificaciones";

        gtk_widget_set_visible(punto, pendientes);
        gtk_widget_set_tooltip_text(boton, nombre);
        gtk_accessible_update_property(GTK_ACCESSIBLE(boton),
                                       GTK_ACCESSIBLE_PROPERTY_LABEL, nombre, -1);

        if (!historial.abierto)
            return;
        const auto cantidad = historial.entradas.size();
        const auto textoTotal = std::to_string(cantidad)
            + (cantidad == 1 ? " aviso" : " avisos");
        gtk_label_set_text(totalAvisos, textoTotal.c_str());
        const bool hayAvisos = !historial.entradas.empty();
        gtk_widget_set_sensitive(vaciar, hayAvisos);
        gtk_widget_set_visible(vacio, !hayAvisos);

        // Conservo cada cabecera para respetar los grupos que ya abrí.
        for (auto& par : grupos) {
            auto& grupo = par.second;
            grupo.cantidad = 0;
            while (auto* fila = gtk_widget_get_first_child(GTK_WIDGET(grupo.avisos)))
                gtk_box_remove(grupo.avisos, fila);
        }

        GtkWidget* anterior = vacio;
        for (const auto& entrada : historial.entradas) {
            auto [it, nuevo] = grupos.try_emplace(entrada.aplicacion);
            auto& grupo = it->second;

            if (nuevo) {
                grupo = crearGrupoHistorial(entrada.aplicacion);
                gtk_box_append(lista, GTK_WIDGET(grupo.desplegable));
            }

            if (grupo.cantidad == 0) {
                auto* cabecera = GTK_WIDGET(grupo.desplegable);
                if (gtk_widget_get_prev_sibling(cabecera) != anterior)
                    gtk_box_reorder_child_after(lista, cabecera, anterior);
                anterior = cabecera;

                if (entrada.icono)
                    gtk_image_set_from_gicon(grupo.icono, entrada.icono.get());
                else
                    gtk_image_set_from_icon_name(grupo.icono, "preferences-system-notifications-symbolic");
            }

            ++grupo.cantidad;
            gtk_box_append(grupo.avisos, crearFilaHistorial(entrada));
        }

        for (auto it = grupos.begin(); it != grupos.end();) {
            auto& grupo = it->second;
            if (grupo.cantidad == 0) {
                gtk_box_remove(lista, GTK_WIDGET(grupo.desplegable));
                it = grupos.erase(it);
            } else {
                const auto cantidad = std::to_string(grupo.cantidad);
                gtk_label_set_text(grupo.contador, cantidad.c_str());
                ++it;
            }
        }

    }
};

struct Servicio;
struct Aviso {
    Servicio* servicio;
    guint id;
    GtkWidget* tarjeta = nullptr;
    guint temporizador = 0;
    guint64 claveHistorial = 0;
};

struct Servicio {
    SophiraNotifications* interfaz;
    GtkWindow* ventana;
    std::map<guint, Aviso> activos;
    guint siguiente = 0;
    guint64 ultimaClaveHistorial = 0;
    HistorialAvisos historial{};
    std::unique_ptr<PanelHistorial> panelHistorial{};

    ~Servicio() {
        for (auto& [id, aviso] : activos)
            g_clear_handle_id(&aviso.temporizador, g_source_remove);
        g_dbus_interface_skeleton_unexport(G_DBUS_INTERFACE_SKELETON(interfaz));
        g_object_unref(interfaz);
    }
};
void retirarTarjeta(Aviso& aviso)
{
    if (!aviso.tarjeta)
        return;

    auto* ventana = aviso.servicio->ventana;
    auto* tarjetas = GTK_BOX(gtk_window_get_child(ventana));
    gtk_box_remove(tarjetas, aviso.tarjeta);
    aviso.tarjeta = nullptr;

    if (!gtk_widget_get_first_child(GTK_WIDGET(tarjetas)))
        gtk_widget_set_visible(GTK_WIDGET(ventana), false);
}
void cerrar(Aviso& aviso, guint motivo)
{
    auto& servicio = *aviso.servicio;
    const guint id = aviso.id;
    g_clear_handle_id(&aviso.temporizador, g_source_remove);
    retirarTarjeta(aviso);
    servicio.activos.erase(id);
    sophira_notifications_emit_notification_closed(servicio.interfaz, id, motivo);
}
GIcon* leerImagenAviso(GVariant* pistas)
{
    gint ancho, alto, pasoFila, bits, canales;
    gboolean tieneAlfa;
    g_autoptr(GVariant) pixeles = nullptr;

    if (!g_variant_lookup(pistas, "image-data", "(iiibii@ay)",
                          &ancho, &alto, &pasoFila, &tieneAlfa,
                          &bits, &canales, &pixeles))
        return nullptr;

    if (ancho <= 0 || alto <= 0 || bits != 8 || canales != (tieneAlfa ? 4 : 3))
        return nullptr;

    const gint64 bytesPorFila = static_cast<gint64>(ancho) * canales;
    if (pasoFila < bytesPorFila)
        return nullptr;

    // La última fila puede venir sin los bytes de relleno.
    const guint64 bytesNecesarios = static_cast<guint64>(alto - 1) * pasoFila + bytesPorFila;
    if (g_variant_get_size(pixeles) < bytesNecesarios)
        return nullptr;

    g_autoptr(GBytes) datos = g_variant_get_data_as_bytes(pixeles);
    auto* imagen = gdk_pixbuf_new_from_bytes(datos, GDK_COLORSPACE_RGB, tieneAlfa,
                                             bits, ancho, alto, pasoFila);
    return imagen ? G_ICON(imagen) : nullptr;
}
GIcon* buscarIconoAviso(const char* nombre)
{
    if (!nombre || !*nombre)
        return nullptr;

    if (g_path_is_absolute(nombre) || g_str_has_prefix(nombre, "file://")) {
        g_autoptr(GFile) archivo = g_file_new_for_commandline_arg(nombre);
        if (g_file_is_native(archivo) &&
            g_file_query_file_type(archivo, G_FILE_QUERY_INFO_NONE, nullptr) == G_FILE_TYPE_REGULAR)
            return g_file_icon_new(archivo);
        return nullptr;
    }

    auto* tema = gtk_icon_theme_get_for_display(gdk_display_get_default());
    if (gtk_icon_theme_has_icon(tema, nombre))
        return g_themed_icon_new(nombre);
    return nullptr;
}
gboolean recibir(SophiraNotifications* interfaz, GDBusMethodInvocation* llamada,
                 const char* app, guint reemplazo, const char* nombreIcono, const char* titulo,
                 const char* cuerpo, const char* const*, GVariant* pistas,
                 gint duracion, Servicio* servicio)
{
    guint id = reemplazo;
    if (!id) {
        do { id = ++servicio->siguiente; }
        while (!id || servicio->activos.contains(id));
    }
    auto [it, nuevo] = servicio->activos.try_emplace(id, Aviso{servicio, id});
    auto& aviso = it->second;
    const char* aplicacion = app;
    g_autoptr(GIcon) icono = leerImagenAviso(pistas);
    if (!icono)
        icono = buscarIconoAviso(nombreIcono);
    g_autoptr(GDesktopAppInfo) ficha = nullptr;
    const char* entrada = nullptr;

    if ((!icono || !*aplicacion) &&
        g_variant_lookup(pistas, "desktop-entry", "&s", &entrada) &&
        *entrada && !g_strstr_len(entrada, -1, "/")) {
        g_autofree char* idEscritorio = g_str_has_suffix(entrada, ".desktop")
            ? g_strdup(entrada) : g_strconcat(entrada, ".desktop", nullptr);
        ficha = g_desktop_app_info_new(idEscritorio);
        if (ficha) {
            if (!*aplicacion)
                aplicacion = g_app_info_get_display_name(G_APP_INFO(ficha));
            if (!icono) {
                g_autofree char* nombre = g_desktop_app_info_get_string(ficha, "Icon");
                icono = buscarIconoAviso(nombre);
            }
        }
    }
    if (nuevo)
        aviso.claveHistorial = ++servicio->ultimaClaveHistorial;

    auto* aplicacionShell = gtk_window_get_application(servicio->ventana);
    g_autoptr(GVariant) noMolestar =
        g_action_group_get_action_state(G_ACTION_GROUP(aplicacionShell), "noMolestar");

    if (g_variant_get_boolean(noMolestar)) {
        retirarTarjeta(aviso);
    } else if (!aviso.tarjeta) {
        aviso.tarjeta = crearTarjetaAviso(titulo, cuerpo, aplicacion, icono);
        auto* clic = gtk_gesture_click_new();
        gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(clic), GDK_BUTTON_PRIMARY);
        g_signal_connect(clic, "released", G_CALLBACK(+[](
            GtkGestureClick*, int, double, double, gpointer datos) {
            cerrar(*static_cast<Aviso*>(datos), 2); // Lo cerré
        }), &aviso);
        gtk_widget_add_controller(aviso.tarjeta, GTK_EVENT_CONTROLLER(clic));
        gtk_widget_set_cursor_from_name(aviso.tarjeta, "pointer");
        auto* tarjetas = GTK_BOX(gtk_window_get_child(servicio->ventana));
        gtk_box_append(tarjetas, aviso.tarjeta);
    } else {
        actualizarTarjetaAviso(aviso.tarjeta, titulo, cuerpo, aplicacion, icono);
    }

    g_clear_handle_id(&aviso.temporizador, g_source_remove);
    guchar urgencia = 1;
    g_variant_lookup(pistas, "urgency", "y", &urgencia);
    const bool critico = urgencia == 2;
    gboolean transitorio = false;
    g_variant_lookup(pistas, "transient", "b", &transitorio);

    servicio->historial.guardar(aviso.claveHistorial, aplicacion, titulo, cuerpo,
                                icono, critico, transitorio);
    if (servicio->panelHistorial)
        servicio->panelHistorial->actualizar();

    g_log("historialAvisos", G_LOG_LEVEL_DEBUG, "Entradas: %zu, sin leer: %s",
          servicio->historial.entradas.size(),
          servicio->historial.haySinLeer() ? "sí" : "no");
    if (aviso.tarjeta) {
        if (critico)
            gtk_widget_add_css_class(aviso.tarjeta, "critica");
        else
            gtk_widget_remove_css_class(aviso.tarjeta, "critica");
    }

    g_clear_handle_id(&aviso.temporizador, g_source_remove);
    if (duracion < 0)
        duracion = critico ? 0 : 5000;
    if (duracion > 0) {
        aviso.temporizador = g_timeout_add_once(duracion, [](gpointer datos) {
            auto& actual = *static_cast<Aviso*>(datos);
            actual.temporizador = 0;
            cerrar(actual, 1); // Expiró.
        }, &aviso);
    }
    if (aviso.tarjeta)
        gtk_window_present(servicio->ventana);
    sophira_notifications_complete_notify(interfaz, llamada, aviso.id);
    return TRUE;
}

gboolean cerrarPorId(SophiraNotifications* interfaz, GDBusMethodInvocation* llamada,
                     guint id, Servicio* servicio)
{
    auto encontrado = servicio->activos.find(id);
    if (encontrado == servicio->activos.end()) {
        g_dbus_method_invocation_return_error_literal(llamada, G_DBUS_ERROR,
            G_DBUS_ERROR_INVALID_ARGS, "El aviso ya no está activo");
        return TRUE;
    }
    cerrar(encontrado->second, 3); // Lo retiró la aplicación.
    sophira_notifications_complete_close_notification(interfaz, llamada);
    return TRUE;
}

gboolean capacidades(SophiraNotifications* interfaz, GDBusMethodInvocation* llamada, gpointer)
{
    const char* lista[] = {"body", nullptr};
    sophira_notifications_complete_get_capabilities(interfaz, llamada, lista);
    return TRUE;
}

gboolean informacion(SophiraNotifications* interfaz, GDBusMethodInvocation* llamada, gpointer)
{
    sophira_notifications_complete_get_server_information(interfaz, llamada,
        "Sophira", "Sophira", "0.1", "1.2");
    return TRUE;
}

} // namespace

bool iniciarServicioAvisos(GtkApplication* app, GError** error, GtkWidget** botonHistorial)
{
    g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, error);
    if (!bus)
        return false;

    g_autoptr(GDBusInterfaceSkeleton) interfaz =
        G_DBUS_INTERFACE_SKELETON(sophira_notifications_skeleton_new());
    if (!g_dbus_interface_skeleton_export(interfaz, bus,
            "/org/freedesktop/Notifications", error))
        return false;

    // DO_NOT_QUEUE evita sustituir a Mako o esperar a que se cierre.
    g_autoptr(GVariant) respuesta = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
        "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName",
        g_variant_new("(su)", "org.freedesktop.Notifications", 4u),
        G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, -1, nullptr, error);
    guint resultado = 0;
    if (respuesta)
        g_variant_get(respuesta, "(u)", &resultado);
    if (resultado != 1) {
        if (respuesta)
            g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_BUSY,
                                "Otro servicio ya recibe las notificaciones en este bus");
        g_dbus_interface_skeleton_unexport(G_DBUS_INTERFACE_SKELETON(interfaz));
        return false;
    }
    g_autoptr(GSimpleAction) noMolestar =
        g_simple_action_new_stateful("noMolestar", nullptr, g_variant_new_boolean(false));
    g_action_map_add_action(G_ACTION_MAP(app), G_ACTION(noMolestar));
    auto* ventana = crearVentanaAvisos(app);
    auto* servicio = new Servicio{SOPHIRA_NOTIFICATIONS(g_steal_pointer(&interfaz)), ventana, {}};
    if (botonHistorial) {
        servicio->panelHistorial = std::make_unique<PanelHistorial>(servicio->historial);
        *botonHistorial = servicio->panelHistorial->boton;
    }
    g_object_set_data_full(G_OBJECT(ventana), "servicio-avisos", servicio,
        [](gpointer datos) { delete static_cast<Servicio*>(datos); });
    g_signal_connect(servicio->interfaz, "handle-notify", G_CALLBACK(recibir), servicio);
    g_signal_connect(servicio->interfaz, "handle-close-notification", G_CALLBACK(cerrarPorId), servicio);
    g_signal_connect(servicio->interfaz, "handle-get-capabilities", G_CALLBACK(capacidades), servicio);
    g_signal_connect(servicio->interfaz, "handle-get-server-information", G_CALLBACK(informacion), servicio);
    return true;
}
