project('sophira', 'c', 'cpp', default_options: ['cpp_std=c++20'])

gnome = import('gnome')
recursos = gnome.compile_resources(
  'sophira-recursos',
  'recursos.xml',
  source_dir: '.',
  c_name: 'sophira_shell',
)

protocolo_avisos = gnome.gdbus_codegen(
  'protocolo-avisos', 'src/notificaciones.xml',
  interface_prefix: 'org.freedesktop.',
  namespace: 'Sophira',
)

subdir('src/panel')

executable(
  'sophira', fuentes_panel,
  'src/main.cpp',
  'src/lanzador.cpp',
  'src/aviso.cpp',
  'src/servicioAvisos.cpp',
  protocolo_avisos,
  'src/reloj.cpp',
  recursos,
  'src/espacios.cpp',
  'src/bateria.cpp',
  'src/volumen.cpp',
  install: true,
  dependencies: [
    dependency('json-glib-1.0'),
    dependency('libpulse'),
    dependency('libpulse-mainloop-glib'),
    dependency('gtk4-layer-shell-0'),
    dependency('gtk4'),
    dependency('gio-unix-2.0'),
  ],
)
