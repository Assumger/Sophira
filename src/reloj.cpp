#include "reloj.hpp"

static gboolean actualizarReloj(gpointer datos)
{
    auto* reloj = GTK_LABEL(datos);
    auto* ahora = g_date_time_new_now_local();
    auto* hora = g_date_time_format(ahora, "%H:%M");
    g_autofree char* fechaCorta = g_date_time_format(ahora, "%a %-d %b");
    g_autofree char* textoReloj = g_markup_printf_escaped(
        "<b>%s</b>  <span weight=\"normal\" alpha=\"82%%\">%s</span>",
        hora, fechaCorta);
    gtk_label_set_markup(reloj, textoReloj);
    auto* fecha = g_date_time_format(ahora, "%A, %d/%m/%Y");
    gtk_widget_set_tooltip_text(GTK_WIDGET(reloj), fecha);
    g_free(fecha);

    const int segundos = g_date_time_get_second(ahora);
    const int milisegundos = g_date_time_get_microsecond(ahora) / 1000;
    const guint espera = (60 - segundos) * 1000 - milisegundos;

    g_free(hora);
    g_date_time_unref(ahora);

    // El temporizador que nos llamó termina al evolver G_SOURCE_REMOVE.
    g_object_steal_data(G_OBJECT(reloj), "temporizador");
    const guint siguiente = g_timeout_add(espera, actualizarReloj, reloj);

    g_object_set_data_full(
        G_OBJECT(reloj), "temporizador", GUINT_TO_POINTER(siguiente),
        [](gpointer id) { g_source_remove(GPOINTER_TO_UINT(id)); }
    );

    return G_SOURCE_REMOVE;
}
GtkWidget* crearReloj()
{
    auto* reloj = gtk_label_new(nullptr);
    actualizarReloj(reloj);
    return reloj;
}
