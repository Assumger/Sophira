project('nyanixShell', 'c', 'cpp', default_options: ['cpp_std=c++20'])

gnome = import('gnome')
recursos = gnome.compile_resources(
  'nyanix-recursos',
  'recursos.xml',
  source_dir: '.',
  c_name: 'nyanix_shell',
)

executable(
  'nyanixShell',
  'src/main.cpp',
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
  ],
)
