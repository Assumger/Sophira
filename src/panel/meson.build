recursos_panel = import('gnome').compile_resources(
  'recursos-panel',
  'panel.gresource.xml',
  source_dir: meson.current_source_dir(),
  c_name: 'sophira_panel',
)

fuentes_panel = files('panel.cpp', 'conexiones.cpp', 'ajustes.cpp', 'deslizante.cpp') + recursos_panel
