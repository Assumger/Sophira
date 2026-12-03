recursos_panel = import('gnome').compile_resources(
  'recursos-panel',
  'panel.gresource.xml',
  source_dir: meson.current_source_dir(),
  c_name: 'nyanix_panel',
)

fuentes_panel = files('panel.cpp', 'conexiones.cpp') + recursos_panel
