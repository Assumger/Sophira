#include "volumen.hpp"

#include <pulse/glib-mainloop.h>
#include <pulse/pulseaudio.h>

namespace {

struct Audio {
    GtkLabel* etiqueta;
    pa_glib_mainloop* bucle;
    pa_context* contexto = nullptr;
    guint reintento = 0;
};

void soltarOperacion(pa_operation* operacion)
{
    if (operacion)
        pa_operation_unref(operacion);
}

void mostrarSalida(pa_context*, const pa_sink_info* salida, int fin, void* datos)
{
    auto* audio = static_cast<Audio*>(datos);
    if (fin < 0) {
        gtk_widget_set_visible(GTK_WIDGET(audio->etiqueta), false);
        return;
    }
    if (!salida)
        return;

    const double nivel = 100.0 * pa_cvolume_avg(&salida->volume) / PA_VOLUME_NORM;
    g_autofree char* texto = g_strdup_printf("%.0f%%", nivel);
    gtk_label_set_text(audio->etiqueta, salida->mute ? "Mute" : texto);

    auto* etiqueta = GTK_WIDGET(audio->etiqueta);
    if (salida->mute)
        gtk_widget_add_css_class(etiqueta, "silenciado");
    else
        gtk_widget_remove_css_class(etiqueta, "silenciado");
    gtk_widget_set_tooltip_text(GTK_WIDGET(audio->etiqueta), salida->description);
    gtk_widget_set_visible(GTK_WIDGET(audio->etiqueta), true);
}

void consultarSalida(pa_context* contexto, Audio* audio)
{
    soltarOperacion(pa_context_get_sink_info_by_name(contexto, "@DEFAULT_SINK@", mostrarSalida, audio));
}

void alCambiarAudio(pa_context* contexto, pa_subscription_event_type_t, uint32_t, void* datos)
{
    consultarSalida(contexto, static_cast<Audio*>(datos));
}

void desconectar(Audio* audio)
{
    if (!audio->contexto)
        return;
    pa_context_set_state_callback(audio->contexto, nullptr, nullptr);
    pa_context_set_subscribe_callback(audio->contexto, nullptr, nullptr);
    pa_context_disconnect(audio->contexto);
    pa_context_unref(audio->contexto);
    audio->contexto = nullptr;
}

void conectar(Audio* audio);

void reintentar(Audio* audio)
{
    gtk_widget_set_visible(GTK_WIDGET(audio->etiqueta), false);
    if (audio->reintento)
        return;
    audio->reintento = g_timeout_add_seconds(5, [](gpointer datos) -> gboolean {
        auto* audio = static_cast<Audio*>(datos);
        audio->reintento = 0;
        desconectar(audio);
        conectar(audio);
        return G_SOURCE_REMOVE;
    }, audio);
}

void alCambiarConexion(pa_context* contexto, void* datos)
{
    auto* audio = static_cast<Audio*>(datos);
    switch (pa_context_get_state(contexto)) {
    case PA_CONTEXT_READY: {
        pa_context_set_subscribe_callback(contexto, alCambiarAudio, audio);
        auto mascara = static_cast<pa_subscription_mask_t>(PA_SUBSCRIPTION_MASK_SINK |
                                                           PA_SUBSCRIPTION_MASK_SERVER);
        soltarOperacion(pa_context_subscribe(contexto, mascara, nullptr, nullptr));
        consultarSalida(contexto, audio);
        break;
    }
    case PA_CONTEXT_FAILED:
    case PA_CONTEXT_TERMINATED:
        reintentar(audio);
        break;
    default:
        break;
    }
}

void conectar(Audio* audio)
{
    audio->contexto = pa_context_new(pa_glib_mainloop_get_api(audio->bucle), "Nyanix Shell");
    if (!audio->contexto) {
        reintentar(audio);
        return;
    }
    pa_context_set_state_callback(audio->contexto, alCambiarConexion, audio);
    if (pa_context_connect(audio->contexto, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) < 0)
        reintentar(audio);
}

void cerrar(gpointer datos)
{
    auto* audio = static_cast<Audio*>(datos);
    if (audio->reintento)
        g_source_remove(audio->reintento);
    desconectar(audio);
    pa_glib_mainloop_free(audio->bucle);
    delete audio;
}

} // namespace

GtkWidget* crearIndicadorVolumen()
{
    auto* etiqueta = gtk_label_new(nullptr);
    gtk_widget_add_css_class(etiqueta, "volumenBarra");
    gtk_label_set_xalign(GTK_LABEL(etiqueta), 0.0f);
    gtk_widget_set_visible(etiqueta, false);
    auto* audio = new Audio{GTK_LABEL(etiqueta), pa_glib_mainloop_new(nullptr)};
    g_object_set_data_full(G_OBJECT(etiqueta), "conexion-audio", audio, cerrar);
    conectar(audio);
    return etiqueta;
}
