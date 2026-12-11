#include "lanzador.hpp"

#include <gtk4-layer-shell.h>

namespace {

struct Lanzador {
    GtkWindow* ventana;
    GtkEntry* entrada;
    GtkListView* lista;
    GtkLabel* mensaje;
    GListStore* catalogo;
    GtkCustomFilter* filtro;
    GtkSingleSelection* seleccion;
    GAppInfoMonitor* monitor;
    bool catalogoPendiente = true;
};

void cargarAplicaciones(Lanzador* lanzador)
{
    if (!lanzador->catalogoPendiente)
        return;

    lanzador->catalogoPendiente = false;
    g_list_store_remove_all(lanzador->catalogo);

    GList* aplicaciones = g_app_info_get_all();
    for (GList* nodo = aplicaciones; nodo; nodo = nodo->next) {
        auto* aplicacion = G_APP_INFO(nodo->data);
        if (g_app_info_should_show(aplicacion))
            g_list_store_append(lanzador->catalogo, aplicacion);
    }
    g_list_free_full(aplicaciones, g_object_unref);

    g_list_store_sort(lanzador->catalogo, [](gconstpointer a, gconstpointer b, gpointer) {
        auto* primera = G_APP_INFO(const_cast<gpointer>(a));
        auto* segunda = G_APP_INFO(const_cast<gpointer>(b));
        return g_utf8_collate(g_app_info_get_display_name(primera),
                              g_app_info_get_display_name(segunda));
    }, nullptr);
}

gboolean coincide(gpointer elemento, gpointer datos)
{
    auto* entrada = GTK_EDITABLE(datos);
    const char* consulta = gtk_editable_get_text(entrada);
    const char* nombre = g_app_info_get_display_name(G_APP_INFO(elemento));
    return !*consulta || g_str_match_string(consulta, nombre, true);
}

void actualizarBusqueda(GtkEditable*, Lanzador* lanzador)
{
    gtk_filter_changed(GTK_FILTER(lanzador->filtro), GTK_FILTER_CHANGE_DIFFERENT);

    guint cantidad = g_list_model_get_n_items(G_LIST_MODEL(lanzador->seleccion));
    auto* desplazamiento = GTK_SCROLLED_WINDOW(
        gtk_widget_get_ancestor(GTK_WIDGET(lanzador->lista), GTK_TYPE_SCROLLED_WINDOW));

    const int filasVisibles = static_cast<int>(MIN(cantidad, 10u));
    gtk_scrolled_window_set_min_content_height(desplazamiento, filasVisibles * 34);
    gtk_widget_set_visible(GTK_WIDGET(desplazamiento), cantidad > 0);
    gtk_label_set_text(lanzador->mensaje, "Sin coincidencias");
    gtk_widget_set_visible(GTK_WIDGET(lanzador->mensaje), cantidad == 0);

    if (cantidad > 0) {
        gtk_single_selection_set_selected(lanzador->seleccion, 0);
        gtk_list_view_scroll_to(lanzador->lista, 0, GTK_LIST_SCROLL_SELECT, nullptr);
    }
}

void ejecutarAplicacion(Lanzador* lanzador, guint posicion)
{
    if (posicion == GTK_INVALID_LIST_POSITION)
        return;

    g_autoptr(GAppInfo) aplicacion = G_APP_INFO(
        g_list_model_get_item(G_LIST_MODEL(lanzador->seleccion), posicion));
    if (!aplicacion)
        return;

    auto* pantalla = gtk_widget_get_display(GTK_WIDGET(lanzador->ventana));
    g_autoptr(GdkAppLaunchContext) contexto = gdk_display_get_app_launch_context(pantalla);
    g_autoptr(GError) error = nullptr;

    if (g_app_info_launch(aplicacion, nullptr, G_APP_LAUNCH_CONTEXT(contexto), &error)) {
        gtk_widget_set_visible(GTK_WIDGET(lanzador->ventana), false);
    } else {
        gtk_label_set_text(lanzador->mensaje, error->message);
        gtk_widget_set_visible(GTK_WIDGET(lanzador->mensaje), true);
    }
}

gboolean alPulsarTecla(GtkEventControllerKey*, guint tecla, guint,
                       GdkModifierType, Lanzador* lanzador)
{
    if (tecla == GDK_KEY_Escape) {
        gtk_widget_set_visible(GTK_WIDGET(lanzador->ventana), false);
        return true;
    }

    if (tecla != GDK_KEY_Up && tecla != GDK_KEY_Down)
        return false;

    guint cantidad = g_list_model_get_n_items(G_LIST_MODEL(lanzador->seleccion));
    if (cantidad == 0)
        return true;

    guint posicion = gtk_single_selection_get_selected(lanzador->seleccion);
    if (posicion == GTK_INVALID_LIST_POSITION)
        posicion = 0;
    else if (tecla == GDK_KEY_Down && posicion + 1 < cantidad)
        ++posicion;
    else if (tecla == GDK_KEY_Up && posicion > 0)
        --posicion;

    gtk_single_selection_set_selected(lanzador->seleccion, posicion);
    gtk_list_view_scroll_to(lanzador->lista, posicion, GTK_LIST_SCROLL_SELECT, nullptr);
    return true;
}

Lanzador* crearLanzador(GtkApplication* app)
{
    auto* lanzador = new Lanzador{};
    auto* ventana = GTK_WINDOW(gtk_application_window_new(app));
    lanzador->ventana = ventana;

    gtk_layer_init_for_window(ventana);
    gtk_layer_set_namespace(ventana, "lanzadorSophira");
    gtk_layer_set_layer(ventana, GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_keyboard_mode(ventana, GTK_LAYER_SHELL_KEYBOARD_MODE_EXCLUSIVE);
    gtk_layer_set_exclusive_zone(ventana, -1);
    gtk_window_set_title(ventana, "Aplicaciones");
    gtk_window_set_decorated(ventana, false);
    gtk_window_set_resizable(ventana, false);
    gtk_window_set_hide_on_close(ventana, true);
    gtk_window_set_default_size(ventana, 420, 1);
    gtk_widget_add_css_class(GTK_WIDGET(ventana), "lanzador");

    auto* caja = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 8));
    gtk_widget_add_css_class(GTK_WIDGET(caja), "cuerpoLanzador");
    gtk_window_set_child(ventana, GTK_WIDGET(caja));

    lanzador->entrada = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_placeholder_text(lanzador->entrada, "Buscar aplicación");
    gtk_accessible_update_property(GTK_ACCESSIBLE(lanzador->entrada),
                                   GTK_ACCESSIBLE_PROPERTY_LABEL, "Buscar aplicación", -1);
    gtk_box_append(caja, GTK_WIDGET(lanzador->entrada));

    lanzador->catalogo = g_list_store_new(G_TYPE_OBJECT);
    lanzador->filtro = gtk_custom_filter_new(coincide, lanzador->entrada, nullptr);
    auto* resultados = gtk_filter_list_model_new(G_LIST_MODEL(lanzador->catalogo),
                                                 GTK_FILTER(lanzador->filtro));
    lanzador->seleccion = gtk_single_selection_new(G_LIST_MODEL(resultados));

    auto* fabrica = gtk_signal_list_item_factory_new();
    g_signal_connect(fabrica, "setup", G_CALLBACK(+[](
        GtkSignalListItemFactory*, GtkListItem* fila, gpointer) {
        auto* nombre = GTK_LABEL(gtk_label_new(nullptr));
        gtk_label_set_xalign(nombre, 0);
        gtk_label_set_ellipsize(nombre, PANGO_ELLIPSIZE_END);
        gtk_list_item_set_child(fila, GTK_WIDGET(nombre));
    }), nullptr);
    g_signal_connect(fabrica, "bind", G_CALLBACK(+[](
        GtkSignalListItemFactory*, GtkListItem* fila, gpointer) {
        auto* aplicacion = G_APP_INFO(gtk_list_item_get_item(fila));
        auto* nombre = GTK_LABEL(gtk_list_item_get_child(fila));
        gtk_label_set_text(nombre, g_app_info_get_display_name(aplicacion));
    }), nullptr);

    lanzador->lista = GTK_LIST_VIEW(gtk_list_view_new(
        GTK_SELECTION_MODEL(lanzador->seleccion), fabrica));
    gtk_list_view_set_single_click_activate(lanzador->lista, true);

    auto* desplazamiento = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
    gtk_scrolled_window_set_policy(desplazamiento, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_max_content_height(desplazamiento, 340);
    gtk_scrolled_window_set_propagate_natural_height(desplazamiento, true);
    gtk_scrolled_window_set_child(desplazamiento, GTK_WIDGET(lanzador->lista));
    gtk_box_append(caja, GTK_WIDGET(desplazamiento));

    lanzador->mensaje = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_wrap(lanzador->mensaje, true);
    gtk_widget_set_visible(GTK_WIDGET(lanzador->mensaje), false);
    gtk_box_append(caja, GTK_WIDGET(lanzador->mensaje));

    g_signal_connect(lanzador->entrada, "changed", G_CALLBACK(actualizarBusqueda), lanzador);
    g_signal_connect(lanzador->entrada, "activate", G_CALLBACK(+[](GtkEntry*, Lanzador* l) {
        ejecutarAplicacion(l, gtk_single_selection_get_selected(l->seleccion));
    }), lanzador);
    g_signal_connect(lanzador->lista, "activate", G_CALLBACK(+[](GtkListView*, guint fila,
                                                                 Lanzador* l) {
        ejecutarAplicacion(l, fila);
    }), lanzador);

    auto* teclado = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(teclado, GTK_PHASE_CAPTURE);
    g_signal_connect(teclado, "key-pressed", G_CALLBACK(alPulsarTecla), lanzador);
    gtk_widget_add_controller(GTK_WIDGET(ventana), teclado);

    lanzador->monitor = g_app_info_monitor_get();
    g_signal_connect(lanzador->monitor, "changed", G_CALLBACK(+[](GAppInfoMonitor*, Lanzador* l) {
        l->catalogoPendiente = true;
    }), lanzador);

    g_object_set_data_full(G_OBJECT(ventana), "lanzadorSophira", lanzador, [](gpointer datos) {
        auto* l = static_cast<Lanzador*>(datos);
        g_signal_handlers_disconnect_by_data(l->monitor, l);
        g_object_unref(l->monitor);
        delete l;
    });

    return lanzador;
}

} //namespace

void abrirLanzador(GSimpleAction*, GVariant*, gpointer datos)
{
    auto* app = GTK_APPLICATION(datos);
    Lanzador* lanzador = nullptr;

    for (GList* nodo = gtk_application_get_windows(app); nodo; nodo = nodo->next) {
        lanzador = static_cast<Lanzador*>(g_object_get_data(G_OBJECT(nodo->data), "lanzadorSophira"));
        if (lanzador)
            break;
    }

    if (!lanzador)
        lanzador = crearLanzador(app);

    cargarAplicaciones(lanzador);
    gtk_editable_set_text(GTK_EDITABLE(lanzador->entrada), "");
    actualizarBusqueda(GTK_EDITABLE(lanzador->entrada), lanzador);
    gtk_window_present(lanzador->ventana);
    gtk_widget_grab_focus(GTK_WIDGET(lanzador->entrada));
}
