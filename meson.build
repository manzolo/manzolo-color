project('manzolo-color', 'c',
  version: '0.3.0',
  license: 'MIT',
  meson_version: '>= 0.56',
  default_options: [
    'c_std=gnu11',
    'warning_level=2',
    'buildtype=release',
  ],
)

app_id = 'it.manzolo.Color'

# GTK3 brings GLib, GIO, Pango and Cairo.
gtk = dependency('gtk+-3.0', version: '>= 3.22')
m = meson.get_compiler('c').find_library('m', required: false)

add_project_arguments(
  '-DAPP_ID="@0@"'.format(app_id),
  '-DAPP_VERSION="@0@"'.format(meson.project_version()),
  # GTK callbacks rarely use all of their arguments.
  '-Wno-unused-parameter',
  '-Wno-missing-field-initializers',
  language: 'c',
)

# Everything but main() is a library, so that the tests can link it.
core = static_library('color-core',
  'src/color.c',
  'src/history.c',
  'src/lens.c',
  'src/picker.c',
  'src/picker-win32.c',
  'src/window.c',
  dependencies: [gtk, m],
)
core_dep = declare_dependency(
  link_with: core,
  include_directories: include_directories('src'),
  dependencies: [gtk, m],
)

# On Windows: the icon inside the .exe, and no console window behind it.
color_sources = ['src/main.c']
if host_machine.system() == 'windows'
  color_sources += import('windows').compile_resources(
    'data' / 'windows' / 'manzolo-color.rc',
    depend_files: 'data' / 'windows' / 'manzolo-color.ico',
  )
endif

color_exe = executable('manzolo-color', color_sources,
  dependencies: core_dep,
  win_subsystem: 'windows',
  install: true,
)

install_data('data' / app_id + '.desktop',
  install_dir: get_option('datadir') / 'applications',
)
install_data('data' / app_id + '.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps',
)

# These need no display.
foreach name : ['color', 'history']
  test(name,
    executable('test-' + name, 'tests' / 'test-' + name + '.c',
      dependencies: core_dep,
    ),
  )
endforeach

if host_machine.system() == 'windows'
  # On the real screen, with the real pointer.
  pick_windows = executable('pick-windows', 'tests' / 'pick-windows.c',
    link_args: ['-static'],
  )
  test('pick-windows', pick_windows, args: [color_exe], timeout: 120,
    suite: 'desktop',
  )
  subdir_done()
endif

# Picking from the screen, with a real pointer on a screen nobody sees
# (Xvfb), and through a desktop portal that is ours (tests/fake-portal.c).
# Skipped where Xvfb, xdotool or dbus-daemon is missing.
paint_color = executable('paint-color', 'tests' / 'paint-color.c',
  dependencies: gtk,
  build_by_default: false,
)
fake_portal = executable('fake-portal', 'tests' / 'fake-portal.c',
  dependencies: dependency('gio-2.0'),
  build_by_default: false,
)
find_color = executable('find-color', 'tests' / 'find-color.c',
  dependencies: gtk,
  build_by_default: false,
)
# Each on a screen of its own: they run at the same time.
test('favorites', find_program('tests' / 'favorites.sh'),
  env: ['COLOR_BUILD=' + meson.current_build_dir()],
  depends: [find_color, color_exe],
  timeout: 120,
  suite: 'window',
)
test('pick', find_program('tests' / 'pick.sh'),
  env: ['COLOR_BUILD=' + meson.current_build_dir()],
  depends: [paint_color, color_exe],
  timeout: 120,
  suite: 'window',
)
test('portal', find_program('tests' / 'portal.sh'),
  env: ['COLOR_BUILD=' + meson.current_build_dir()],
  depends: [fake_portal, color_exe],
  timeout: 120,
  suite: 'window',
)
