#include "ajustes.hpp"
#include "deslizante.hpp"

#include <cmath>
#include <cstring>

namespace {

GSubprocess* volumen(GSubprocessLauncher* lanzador, const char* porcentaje, GError** error)
{
    constexpr auto salida = "@DEFAULT_AUDIO_SINK@";
    if (porcentaje)
        return g_subprocess_launcher_spawn(lanzador, error, "wpctl", "set-volume", "--limit", "1",
                                           salida, porcentaje, nullptr);
    return g_subprocess_launcher_spawn(lanzador, error, "wpctl", "get-volume", salida, nullptr);
}

std::optional<Nivel> leerVolumen(const char* texto)
{
    constexpr char prefijo[] = "Volume:";
    if (!texto || !g_str_has_prefix(texto, prefijo))
        return {};
    const char* inicio = texto + sizeof(prefijo) - 1;
    char* fin = nullptr;
    double valor = g_ascii_strtod(inicio, &fin);
    if (fin == inicio || !std::isfinite(valor) || valor < 0 || valor > 1000)
        return {};
    return Nivel{static_cast<int>(std::lround(100 * valor)), std::strstr(fin, "[MUTED]") != nullptr};
}

GSubprocess* brillo(GSubprocessLauncher* lanzador, const char* porcentaje, GError** error)
{
    if (porcentaje)
        return g_subprocess_launcher_spawn(lanzador, error, "brightnessctl", "-c", "backlight",
                                           "set", porcentaje, nullptr);
    return g_subprocess_launcher_spawn(lanzador, error, "brightnessctl", "-m", "-c", "backlight",
                                       "info", nullptr);
}

std::optional<Nivel> leerBrillo(const char* texto)
{
    if (!texto)
        return {};
    g_auto(GStrv) campos = g_strsplit(texto, ",", 5);
    if (g_strv_length(campos) != 5 || !g_str_equal(campos[1], "backlight"))
        return {};
    char* fin = nullptr;
    auto nivel = g_ascii_strtoll(campos[3], &fin, 10);
    if (fin == campos[3] || !g_str_equal(fin, "%") || nivel < 0 || nivel > 100)
        return {};
    return Nivel{static_cast<int>(nivel)};
}

constexpr Ajuste pantalla{"Brillo", "display-brightness-symbolic", 1, brillo, leerBrillo};
constexpr Ajuste audio{"Volumen", "audio-volume-medium-symbolic", 0, volumen, leerVolumen};

} // namespace
std::optional<Nivel> consultarNivelActual(bool brillo, GError** error)
{
    const auto& ajuste = brillo ? pantalla : audio;
    g_autoptr(GSubprocessLauncher) lanzador =
        g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE);
    g_subprocess_launcher_setenv(lanzador, "LC_ALL", "C", true);

    g_autoptr(GSubprocess) proceso = ajuste.ejecutar(lanzador, nullptr, error);
    if (!proceso)
        return {};

    g_autofree char* salida = nullptr;
    if (!g_subprocess_communicate_utf8(proceso, nullptr, nullptr, &salida, nullptr, error) ||
        !g_subprocess_wait_check(proceso, nullptr, error))
        return {};

    auto nivel = ajuste.interpretar(salida);
    if (!nivel)
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                    "No pude interpretar el nivel de %s.", ajuste.titulo);

    return nivel;
}

GtkWidget* crearPaginaAjustes()
{
    auto* caja = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_widget_add_css_class(caja, "tarjetaAjustes");
    gtk_widget_set_valign(caja, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(caja), crearDeslizante(audio));
    gtk_box_append(GTK_BOX(caja), crearDeslizante(pantalla));
    return caja;
}
