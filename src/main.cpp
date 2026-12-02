#include <gtk/gtk.h>
#include <gtk4-layer-shell.h>
#include <iostream>

int main()
{
    std::cout << "GTK "
              << gtk_get_major_version() << '.'
              << gtk_get_minor_version() << '.'
              << gtk_get_micro_version() << '\n';

    std::cout << "GTK4 Layer Shell "
              << gtk_layer_get_major_version() << '.'
              << gtk_layer_get_minor_version() << '.'
              << gtk_layer_get_micro_version() << '\n';
}
