project(
  'udo',
  'c',
  version: '1.0.4',
  license: 'MIT',
  meson_version: '>=1.3.1',
  default_options: [
    'warning_level=2',
    'werror=true',
    'prefix=/usr/'
  ],
)

pargs = []
cc = meson.get_compiler('c')
project_name = meson.project_name()
so_version = meson.project_version()
src_root_dir = meson.current_source_dir()
build_root_dir = meson.current_build_dir()

file_offset_bits = get_option('file-offset-bits')
file_ops = get_option('file-ops')
jpool = get_option('jpool')
shm = get_option('shm')
sock_tcp = get_option('sock-tcp')
sock_udp = get_option('sock-udp')
csock_raw = get_option('csock-raw')
usock_tcp = get_option('usock-tcp')
usock_udp = get_option('usock-udp')
vsock_tcp = get_option('vsock-tcp')
vsock_udp = get_option('vsock-udp')

inc = include_directories('include')

pargs += [
  '-DUDO_VERSION_MAJOR=@0@'.format(so_version.split('.')[0]),
  '-DUDO_VERSION_MINOR=@0@'.format(so_version.split('.')[1]),
  '-DUDO_VERSION_PATCH=@0@'.format(so_version.split('.')[2]),
  '-D_FILE_OFFSET_BITS=@0@'.format(file_offset_bits)
]

subdir('include')
subdir('src')

libudo = library(
  project_name, fs,
  version: so_version,
  include_directories: inc,
  dependencies: libudo_deps,
  c_args: pargs,
  install: true
)

libudo_a = static_library(
  project_name, fs,
  include_directories: inc,
  dependencies: libudo_deps,
  c_args: pargs,
  install: true
)

pkg = import('pkgconfig')

pkgsubdirs = []

pkglibs_shared = [
  libudo,
  libudo_deps,
]

pkglibs_private = [
  libudo_a,
  libudo_deps,
]

pkg.generate(libraries: pkglibs_shared,
             libraries_private: pkglibs_private,
             subdirs : pkgsubdirs,
             version : so_version,
             name : project_name,
             filebase : project_name,
             description : 'A common utility library for C programs/libraries.')

if get_option('tests')
  subdir('tests')
endif

if get_option('docs')
  docs_dir = src_root_dir + '/docs'
  docs_build_dir = build_root_dir + '/docs'

  doxygen = find_program('doxygen', required: true)
  sphinx = find_program('sphinx-build-5', 'sphinx-build', required: true)

  if doxygen.found()
    doxygen_str = ''''EOF'
PROJECT_NAME   = @0@
INPUT          = src include
RECURSIVE      = NO
GENERATE_HTML  = NO
GENERATE_LATEX = NO
GENERATE_XML   = YES
XML_OUTPUT     = @1@/docs-xml
EOF'''.format(project_name, build_root_dir)

    docs_doxygen = custom_target('docs-doxygen',
                                 command: [doxygen, '-', '<<', doxygen_str],
                                 input: [], output: 'docs-xml', install: false,
                                 install_dir: '', build_by_default: false,
                                 build_always_stale: true)
  endif

  if sphinx.found()
    subdir('docs')
    custom_target('docs',
                  input: docs_doxygen,
                  command: [sphinx, '-W', '-b', 'html', docs_dir, '@OUTPUT@'],
                  input: docs_src, output: 'docs', install: false, install_dir: '',
                  build_by_default: false, build_always_stale: true)
  endif
endif
