project('nyanixShell', 'cpp', default_options: ['cpp_std=c++20'])

executable(
  'nyanixShell',
  'src/main.cpp',
  'src/reloj.cpp',
  'src/espacios.cpp',
  'src/bateria.cpp',
  dependencies: [
    dependency('json-glib-1.0'),
    dependency('gtk4-layer-shell-0'),
    dependency('gtk4'),
  ],
)
