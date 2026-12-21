docs_src = files([
  'api.rst',
  'build.rst',
  'csock-raw.rst',
  'file-ops.rst',
  'futex.rst',
  'jpool.rst',
  'index.rst',
  'log.rst',
  'macros.rst',
  'mm.rst',
  'shm.rst',
  'sock-tcp.rst',
  'sock-udp.rst',
  'usock-tcp.rst',
  'usock-udp.rst',
  'version.rst',
  'vsock-tcp.rst',
  'vsock-udp.rst',
])

conf_data = configuration_data()
conf_data.set('PROJECT_NAME', project_name)
conf_data.set('PROJECT_ROOT', src_root_dir)
conf_data.set('XML_OUTPUT', docs_build_dir)

conf_doxy = configure_file(input: 'Doxyfile.in',
                           output: 'Doxyfile',
                           configuration: conf_data,
                           install: false)
