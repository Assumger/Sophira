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

constexpr Ajuste audio{"Volumen", 0, volumen, leerVolumen};

} // namespace

GtkWidget* crearPaginaAjustes()
{
    auto* caja = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_widget_set_valign(caja, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(caja), crearDeslizante(audio));
    return caja;
}
