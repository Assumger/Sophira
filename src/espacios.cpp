#include "espacios.hpp"

#include <gio/gio.h>
#include <json-glib/json-glib.h>
#include <algorithm>
#include <cstring>
#include <vector>
#include <string>

namespace {

struct Espacio {
    gint64 id;
    int indice;
    std::string salida;
    GtkWidget* widget = nullptr;
};

struct Escucha {
    GtkBox* grupo;
    std::vector<Espacio> espacios;
    std::string salidaVisible;
    GCancellable* cancelar = g_cancellable_new();
    GSocketConnection* conexion = nullptr;
    GDataInputStream* entrada = nullptr;
};

// Todos los callbacks se ejecutan en el hilo de GTK.
void alCerrarGrupo(gpointer datos, GObject*)
{
    auto* escucha = static_cast<Escucha*>(datos);
    escucha->grupo = nullptr;
    g_cancellable_cancel(escucha->cancelar);
}

void vaciar(GtkBox* grupo)
{
    while (auto* hijo = gtk_widget_get_first_child(GTK_WIDGET(grupo)))
        gtk_box_remove(grupo, hijo);
}

void terminar(Escucha* escucha, const GError* error)
{
    if (escucha->grupo) {
        vaciar(escucha->grupo);
        gtk_box_append(escucha->grupo, gtk_label_new("—"));
        g_object_weak_unref(G_OBJECT(escucha->grupo), alCerrarGrupo, escucha);
        if (error)
            g_warning("No pude seguir los espacios de Niri: %s", error->message);
    }
    g_clear_object(&escucha->entrada);
    g_clear_object(&escucha->conexion);
    g_object_unref(escucha->cancelar);
    delete escucha;
}

// Niri recibe las acciones en una conexión distinta de la suscripción a eventos.
void enviarEnfoque(gpointer datos, gpointer)
{
    g_autofree char* peticion = static_cast<char*>(datos);
    const char* ruta = g_getenv("NIRI_SOCKET");
    if (!ruta || !*ruta)
        return;
    g_autoptr(GSocketClient) cliente = g_socket_client_new();
    g_socket_client_set_timeout(cliente, 3);
    g_autoptr(GSocketAddress) direccion = g_unix_socket_address_new(ruta);
    g_autoptr(GError) error = nullptr;
    g_autoptr(GSocketConnection) conexion = g_socket_client_connect(
        cliente, G_SOCKET_CONNECTABLE(direccion), nullptr, &error);
    if (conexion) {
        auto* flujo = G_IO_STREAM(conexion);
        if (g_output_stream_write_all(g_io_stream_get_output_stream(flujo), peticion,
                                      std::strlen(peticion), nullptr, nullptr, &error)) {
            g_autoptr(GDataInputStream) entrada = g_data_input_stream_new(g_io_stream_get_input_stream(flujo));
            g_autofree char* linea = g_data_input_stream_read_line(entrada, nullptr, nullptr, &error);
            if (linea) {
                g_autoptr(JsonParser) parser = json_parser_new();
                if (json_parser_load_from_data(parser, linea, -1, &error)) {
                    auto* raiz = json_parser_get_root(parser);
                    if (raiz && JSON_NODE_HOLDS_OBJECT(raiz) &&
                        json_object_has_member(json_node_get_object(raiz), "Ok"))
                        return;
                    g_warning("Niri rechazó el cambio de espacio: %s", linea);
                    return;
                }
            }
        }
    }
    g_warning("No pude cambiar de espacio: %s", error ? error->message : "conexión cerrada");
}

void alPulsar(GtkButton* boton, gpointer datos)
{
    auto* grupo = gtk_widget_get_parent(GTK_WIDGET(boton));
    auto* cola = static_cast<GThreadPool*>(g_object_get_data(G_OBJECT(grupo), "acciones-niri"));
    if (!cola)
        return;
    g_autoptr(GError) error = nullptr;
    // GLib añade la tarea a la cola incluso si falla la creación de un hilo.
    if (!g_thread_pool_push(cola, g_strdup(static_cast<const char*>(datos)), &error))
        g_warning("No pude iniciar la tarea de enfoque: %s", error->message);
}

GtkWidget* crearElemento(const Espacio& espacio)
{
    auto* boton = gtk_button_new_with_label(std::to_string(espacio.indice).c_str());
    gtk_button_set_has_frame(GTK_BUTTON(boton), false);
    auto* peticion = g_strdup_printf("{\"Action\":{\"FocusWorkspace\":{\"reference\":{\"Id\":%" G_GINT64_FORMAT "}}}}\n", espacio.id);
    g_signal_connect_data(boton, "clicked", G_CALLBACK(alPulsar), peticion,
                          [](gpointer datos, GClosure*) { g_free(datos); }, G_CONNECT_DEFAULT);
    return boton;
}

void mostrarEnfocado(Escucha* escucha, gint64 id, bool reconstruir)
{
    auto& espacios = escucha->espacios;
    auto actual = std::find_if(espacios.begin(), espacios.end(),
                               [id](const Espacio& espacio) { return espacio.id == id; });
    if (actual == espacios.end()) {
        vaciar(escucha->grupo);
        gtk_box_append(escucha->grupo, gtk_label_new("—"));
        for (auto& espacio : espacios)
            espacio.widget = nullptr;
        escucha->salidaVisible.clear();
        return;
    }

    if (reconstruir || !actual->widget || escucha->salidaVisible != actual->salida) {
        vaciar(escucha->grupo);
        escucha->salidaVisible = actual->salida;
        for (auto& espacio : espacios) {
            espacio.widget = nullptr;
            if (espacio.salida == actual->salida) {
                espacio.widget = crearElemento(espacio);
                gtk_box_append(escucha->grupo, espacio.widget);
            }
        }
    }

    for (const auto& espacio : espacios) {
        if (!espacio.widget)
            continue;
        if (espacio.id == id)
            gtk_widget_add_css_class(espacio.widget, "actual");
        else
            gtk_widget_remove_css_class(espacio.widget, "actual");
    }
}

void aplicarEvento(Escucha* escucha, JsonObject* evento)
{
    if (json_object_has_member(evento, "WorkspacesChanged")) {
        auto* cambio = json_object_get_object_member(evento, "WorkspacesChanged");
        auto* lista = json_object_get_array_member(cambio, "workspaces");
        escucha->espacios.clear();
        gint64 enfocado = -1;
        for (guint i = 0; i < json_array_get_length(lista); ++i) {
            auto* espacio = json_array_get_object_element(lista, i);
            const auto id = json_object_get_int_member(espacio, "id");
            const int indice = json_object_get_int_member(espacio, "idx");
            const char* salida = json_object_get_string_member_with_default(espacio, "output", "");
            escucha->espacios.push_back({id, indice, salida ? salida : ""});
            if (json_object_get_boolean_member(espacio, "is_focused"))
                enfocado = id;
        }
        std::sort(escucha->espacios.begin(), escucha->espacios.end(),
                  [](const Espacio& a, const Espacio& b) { return a.indice < b.indice; });
        mostrarEnfocado(escucha, enfocado, true);
    } else if (json_object_has_member(evento, "WorkspaceActivated")) {
        auto* cambio = json_object_get_object_member(evento, "WorkspaceActivated");
        if (json_object_get_boolean_member(cambio, "focused"))
            mostrarEnfocado(escucha, json_object_get_int_member(cambio, "id"), false);
    }
}

void recibirLinea(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    auto* escucha = static_cast<Escucha*>(datos);
    g_autoptr(GError) error = nullptr;
    g_autofree char* linea = g_data_input_stream_read_line_finish(
        G_DATA_INPUT_STREAM(origen), resultado, nullptr, &error);
    if (!linea || !escucha->grupo) {
        terminar(escucha, error);
        return;
    }

    g_autoptr(JsonParser) parser = json_parser_new();
    if (!json_parser_load_from_data(parser, linea, -1, &error)) {
        terminar(escucha, error);
        return;
    }
    auto* raiz = json_parser_get_root(parser);
    if (raiz && JSON_NODE_HOLDS_OBJECT(raiz)) {
        auto* evento = json_node_get_object(raiz);
        if (json_object_has_member(evento, "Err")) {
            g_warning("Niri rechazó EventStream: %s", linea);
            terminar(escucha, nullptr);
            return;
        }
        aplicarEvento(escucha, evento);
    }

    g_data_input_stream_read_line_async(escucha->entrada, G_PRIORITY_DEFAULT,
                                        escucha->cancelar, recibirLinea, escucha);
}

void alEnviarPeticion(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    auto* escucha = static_cast<Escucha*>(datos);
    g_autoptr(GError) error = nullptr;
    if (!g_output_stream_write_all_finish(G_OUTPUT_STREAM(origen), resultado, nullptr, &error)
        || !escucha->grupo) {
        terminar(escucha, error);
        return;
    }
    auto* entrada = g_io_stream_get_input_stream(G_IO_STREAM(escucha->conexion));
    escucha->entrada = g_data_input_stream_new(entrada);
    g_data_input_stream_read_line_async(escucha->entrada, G_PRIORITY_DEFAULT,
                                        escucha->cancelar, recibirLinea, escucha);
}

void alConectar(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    auto* escucha = static_cast<Escucha*>(datos);
    g_autoptr(GError) error = nullptr;
    escucha->conexion = g_socket_client_connect_finish(G_SOCKET_CLIENT(origen), resultado, &error);
    if (!escucha->conexion || !escucha->grupo) {
        terminar(escucha, error);
        return;
    }
    static constexpr char peticion[] = "\"EventStream\"\n";
    auto* salida = g_io_stream_get_output_stream(G_IO_STREAM(escucha->conexion));
    g_output_stream_write_all_async(salida, peticion, sizeof(peticion) - 1,
                                    G_PRIORITY_DEFAULT, escucha->cancelar, alEnviarPeticion, escucha);
}

} // namespace

GtkWidget* crearIndicadorEspacio()
{
    auto* grupo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(grupo, "espacios");
    gtk_box_append(GTK_BOX(grupo), gtk_label_new("—"));
    const char* ruta = g_getenv("NIRI_SOCKET");
    if (!ruta || !*ruta)
        return grupo;

    g_autoptr(GError) error = nullptr;
    auto* cola = g_thread_pool_new_full(enviarEnfoque, nullptr, g_free, 1, false, &error);
    if (cola)
        g_object_set_data_full(G_OBJECT(grupo), "acciones-niri", cola, [](gpointer datos) {
            g_thread_pool_free(static_cast<GThreadPool*>(datos), true, false);
        });
    else
        g_warning("No pude preparar los clics de la barra: %s", error->message);

    auto* escucha = new Escucha{};
    escucha->grupo = GTK_BOX(grupo);
    g_object_weak_ref(G_OBJECT(grupo), alCerrarGrupo, escucha);
    g_autoptr(GSocketClient) cliente = g_socket_client_new();
    g_autoptr(GSocketAddress) direccion = g_unix_socket_address_new(ruta);
    g_socket_client_connect_async(cliente, G_SOCKET_CONNECTABLE(direccion), escucha->cancelar,
                                  alConectar, escucha);
    return grupo;
}
