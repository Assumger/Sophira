#include "espacios.hpp"

#include <gio/gio.h>
#include <json-glib/json-glib.h>
#include <map>
#include <string>

namespace {

struct Escucha {
    GtkLabel* etiqueta;
    std::map<gint64, int> indices;
    GCancellable* cancelar = g_cancellable_new();
    GSocketConnection* conexion = nullptr;
    GDataInputStream* entrada = nullptr;
};

// Todos los callbacks se ejecutan en el hilo de GTK.
void alCerrarEtiqueta(gpointer datos, GObject*)
{
    auto* escucha = static_cast<Escucha*>(datos);
    escucha->etiqueta = nullptr;
    g_cancellable_cancel(escucha->cancelar);
}

void terminar(Escucha* escucha, const GError* error)
{
    if (escucha->etiqueta) {
        gtk_label_set_text(escucha->etiqueta, "—");
        g_object_weak_unref(G_OBJECT(escucha->etiqueta), alCerrarEtiqueta, escucha);
        if (error)
            g_warning("No pude seguir los espacios de Niri: %s", error->message);
    }
    g_clear_object(&escucha->entrada);
    g_clear_object(&escucha->conexion);
    g_object_unref(escucha->cancelar);
    delete escucha;
}

void mostrarIndice(GtkLabel* etiqueta, int indice)
{
    gtk_label_set_text(etiqueta, indice > 0 ? std::to_string(indice).c_str() : "—");
}

void aplicarEvento(Escucha* escucha, JsonObject* evento)
{
    if (json_object_has_member(evento, "WorkspacesChanged")) {
        auto* cambio = json_object_get_object_member(evento, "WorkspacesChanged");
        auto* espacios = json_object_get_array_member(cambio, "workspaces");
        escucha->indices.clear();
        int enfocado = 0;
        for (guint i = 0; i < json_array_get_length(espacios); ++i) {
            auto* espacio = json_array_get_object_element(espacios, i);
            const auto id = json_object_get_int_member(espacio, "id");
            const int indice = json_object_get_int_member(espacio, "idx");
            escucha->indices[id] = indice;
            if (json_object_get_boolean_member(espacio, "is_focused"))
                enfocado = indice;
        }
        mostrarIndice(escucha->etiqueta, enfocado);
    } else if (json_object_has_member(evento, "WorkspaceActivated")) {
        auto* cambio = json_object_get_object_member(evento, "WorkspaceActivated");
        if (json_object_get_boolean_member(cambio, "focused")) {
            const auto id = json_object_get_int_member(cambio, "id");
            const auto encontrado = escucha->indices.find(id);
            mostrarIndice(escucha->etiqueta, encontrado == escucha->indices.end() ? 0 : encontrado->second);
        }
    }
}

void recibirLinea(GObject* origen, GAsyncResult* resultado, gpointer datos)
{
    auto* escucha = static_cast<Escucha*>(datos);
    g_autoptr(GError) error = nullptr;
    g_autofree char* linea = g_data_input_stream_read_line_finish(
        G_DATA_INPUT_STREAM(origen), resultado, nullptr, &error);
    if (!linea || !escucha->etiqueta) {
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
        || !escucha->etiqueta) {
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
    if (!escucha->conexion || !escucha->etiqueta) {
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
    auto* etiqueta = gtk_label_new("—");
    const char* ruta = g_getenv("NIRI_SOCKET");
    if (!ruta || !*ruta)
        return etiqueta;

    auto* escucha = new Escucha{};
    escucha->etiqueta = GTK_LABEL(etiqueta);
    g_object_weak_ref(G_OBJECT(etiqueta), alCerrarEtiqueta, escucha);
    g_autoptr(GSocketClient) cliente = g_socket_client_new();
    g_autoptr(GSocketAddress) direccion = g_unix_socket_address_new(ruta);
    g_socket_client_connect_async(cliente, G_SOCKET_CONNECTABLE(direccion), escucha->cancelar,
                                  alConectar, escucha);
    return etiqueta;
}
