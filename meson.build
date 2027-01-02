project('elma', 'c', 'cpp', version: '1.4.0.beta1', meson_version: '>=1.11.0', default_options: ['cpp_std=c++20'])

python = import('python').find_installation()

version_parts = meson.project_version().split('.')
add_project_arguments('-DELMA_VERSION="@0@"'.format(meson.project_version()), language: 'cpp')
add_project_arguments('-DELMA_VERSION_MAJOR=@0@'.format(version_parts[0]), language: 'cpp')
add_project_arguments('-DELMA_VERSION_MINOR=@0@'.format(version_parts[1]), language: 'cpp')
add_project_arguments('-DELMA_VERSION_PATCH=@0@'.format(version_parts.get(2, 0)), language: 'cpp')
beta = version_parts.get(3, '0')
if beta.contains('beta0')
    error('beta version cannot be 0')
endif
if beta != '0' and not beta.startswith('beta')
    error('beta version must be in the format "beta1", "beta2", etc.')
endif
beta = beta.replace('beta', '')
add_project_arguments('-DELMA_VERSION_BETA=@0@'.format(beta), language: 'cpp')

if get_option('buildtype') == 'debug' or get_option('buildtype') == 'debugoptimized'
    add_project_arguments('-DDEBUG', language: 'cpp')
endif

if get_option('profile_performance') == true
    add_project_arguments('-DPROFILE_PERFORMANCE', language: 'cpp')
endif

if get_option('curl_verbose') == true
    add_project_arguments('-DCURL_VERBOSE', language: 'cpp')
endif

base_sources = files(
    'src/api/api.cpp',
    'src/api/curl_wrapper.cpp',
    'src/api/deserialize.cpp',
    'src/box.cpp',
    'src/debug/profiler.cpp',
    'src/editor/canvas.cpp',
    'src/editor/dialog.cpp',
    'src/editor/editor.cpp',
    'src/editor/help.cpp',
    'src/editor/screen_pic.cpp',
    'src/editor/tool.cpp',
    'src/editor/topology.cpp',
    'src/editor/window.cpp',
    'src/eol/battle.cpp',
    'src/eol/checkpoint.cpp',
    'src/eol/checkpoint_json.cpp',
    'src/eol/checkpoint_table.cpp',
    'src/eol/clickable.cpp',
    'src/eol/console.cpp',
    'src/eol/eol_table.cpp',
    'src/eol/eol.cpp',
    'src/eol/help_table.cpp',
    'src/eol/kuski.cpp',
    'src/eol/settings.cpp',
    'src/eol/status_messages.cpp',
    'src/eol/overlays.cpp',
    'src/game/camera.cpp',
    'src/game/driver.cpp',
    'src/game/fps.cpp',
    'src/game/game.cpp',
    'src/game/input.cpp',
    'src/game/level_load.cpp',
    'src/game/qopen.cpp',
    'src/game/recorder.cpp',
    'src/game/state.cpp',
    'src/glad/glad.c',
    'src/level/level.cpp',
    'src/level/object.cpp',
    'src/level/polygon.cpp',
    'src/level/segments.cpp',
    'src/level/sprite.cpp',
    'src/log.cpp',
    'src/menu/ball_collision.cpp',
    'src/menu/ball_handler.cpp',
    'src/menu/ball.cpp',
    'src/menu/best_times.cpp',
    'src/menu/controls.cpp',
    'src/menu/dialog.cpp',
    'src/menu/external.cpp',
    'src/menu/intro.cpp',
    'src/menu/main.cpp',
    'src/menu/nav.cpp',
    'src/menu/options.cpp',
    'src/menu/pic.cpp',
    'src/menu/play.cpp',
    'src/menu/player.cpp',
    'src/menu/rec_list.cpp',
    'src/menu/replay_cache.cpp',
    'src/menu/replay.cpp',
    'src/menu/skip.cpp',
    'src/physics/collision.cpp',
    'src/physics/flagtag.cpp',
    'src/physics/forces.cpp',
    'src/physics/init.cpp',
    'src/physics/move.cpp',
    'src/physics/pacer.cpp',
    'src/pic/abc8.cpp',
    'src/pic/anim.cpp',
    'src/pic/lgr.cpp',
    'src/pic/pic8.cpp',
    'src/pic/piclist.cpp',
    'src/pic/surface.cpp',
    'src/platform/sdl/gl_renderer.cpp',
    'src/platform/sdl/keyboard.cpp',
    'src/platform/sdl/scancode.cpp',
    'src/platform/sdl/sdl.cpp',
    'src/platform/text_input.cpp',
    'src/platform/utils.cpp',
    'src/renderer/affine.cpp',
    'src/renderer/canvas.cpp',
    'src/renderer/grass.cpp',
    'src/renderer/object_overlay.cpp',
    'src/renderer/render.cpp',
    'src/renderer/timer.cpp',
    'src/sound/engine.cpp',
    'src/sound/wav.cpp',
    'src/systems_init.cpp',
    'src/util/file_iter.cpp',
    'src/util/stopwatch.cpp',
    'src/util/util.cpp',
    'src/update.cpp',
    'src/vect2.cpp',
)

elma_sources = base_sources + files(
    'src/main.cpp',
)

elma_inc = include_directories('include')
test_inc = include_directories('include', 'tests')

cpp = meson.get_compiler('cpp')
link_args = []
cpp_args = []
deps = []

# Required for nlohmann_json on Apple clang < 12
if cpp.get_id() == 'clang' and cpp.version().version_compare('<12.0')
    add_project_arguments('-DJSON_HAS_CPP_17', language: 'cpp')
endif

win_subsystem = 'windows'
if cpp.get_id() == 'msvc'
    # Conforming preprocessor required for __VA_OPT__
    cpp_args += ['/Zc:preprocessor']

    if get_option('buildtype') == 'debug' or get_option('buildtype') == 'debugoptimized' or get_option('profile_performance') == true
        # Allows printf when debugging
        win_subsystem = 'console'
    endif

    if win_subsystem == 'windows'
        # Override windows subsystem entrypoint to main instead of WinMain
        link_args += ['/ENTRY:mainCRTStartup']
    endif
else
    cpp_args += ['-Wno-deprecated-declarations', '-Wunreachable-code']
endif

gl_dep = dependency('gl', required: true)

libcurl_dep = dependency('libcurl',
    version : '>=8.12.1',
    include_type: 'system',
    static: build_machine.system() == 'windows',
    default_options: {
        # See meson_options.txt, meson.build, CURL-DISABLE.md and INSTALL-CMAKE.md in libcurl
        # See also https://curl.se/libcurl/c/curl_version_info.html

        # In order of meson_options.txt:

        # Build
        'tests': 'disabled',
        'unittests': 'disabled',
        'tool': 'disabled',

        # CA
        'ca_bundle': 'auto', # Linux
        'ca_path': 'auto', # Linux
        'ca_fallback': false,

        # Features
        'bindlocal': 'disabled', # CURLOPT_INTERFACE
        'brotli': 'disabled', # CURLOPT_ACCEPT_ENCODING
        'cookies': 'enabled',
        'doh': 'disabled', # CURLOPT_DOH_URL
        'form-api': 'disabled', # deprecated curl_formadd()/curl_formget()
        'getoptions': 'disabled', # curl_easy_option_by_name()/curl_easy_option_by_id()
        'gsasl': 'disabled', # IMAP/SMTP auth - https://gitlab.com/gsasl/gsasl
        'http2': 'auto', # missing .wrap file on Windows https://github.com/nghttp2/nghttp2
        'ipv6': 'disabled',
        'libcurl-option': 'disabled', # curl --libcurl file.c https://example.com
        'libz': 'disabled', # CURLOPT_ACCEPT_ENCODING
        'mime': 'enabled', # Mime Headers
        'netrc': 'disabled', # CURLOPT_NETRC
        'parsedate': 'disabled', # curl_getdate()
        'progress-meter': 'disabled', # command-line progress meter
        'proxy': 'disabled', # CURLOPT_PROXY
        'psl': 'disabled', # https://publicsuffix.org/, https://curl.se/libcurl/security.html
        'sha512_256': 'disabled', # only used in CURLAUTH_DIGEST
        'shuffle-dns': 'disabled', # CURLOPT_DNS_SHUFFLE_ADDRESSES
        'socketpair': 'enabled', # curl_multi_poll()
        'sspi': build_machine.system() == 'windows' ? 'enabled' : 'disabled', # required for Schannel (SSL)
        'unixsockets': 'disabled', # CURLOPT_UNIX_SOCKET_PATH
        'verbose-strings': 'enabled', # Error messages
        'websockets': 'disabled', # API: Websocket
        'zstd': 'disabled', # CURLOPT_ACCEPT_ENCODING

        # Asynchronous DNS
        'asynchdns': 'enabled', # faster multi interface

        # Authentication
        'aws': 'disabled',
        'basic-auth': 'disabled',
        'bearer-auth': 'disabled',
        'digest-auth': 'disabled',
        'kerberos-auth': 'disabled',
        'negotiate-auth': 'disabled',

        # GSS API
        'gss-api': 'disabled',

        # IDN
        'idn': 'disabled', # Internationalized domain name

        # HTTP
        'alt-svc': 'disabled', # elma.online provides HTTP3 via alt-svc, but HTTP3 is not currently supported in 8.12.1 via meson.build
        'headers-api': 'enabled', # curl_easy_header()
        'hsts': 'disabled', # CURLOPT_HSTS_CTRL
        'http-auth': 'disabled', # CURLOPT_HTTPAUTH

        # NTLM
        'ntlm': 'disabled',

        # SSH
        'ssh': 'disabled',

        # SSL
        'ssl': 'enabled',
        'tls-srp': 'disabled', # deprecated CURLOPT_TLSAUTH_TYPE

        # Protocols
        'dict': 'disabled',
        'file': 'disabled',
        'ftp': 'disabled',
        'gopher': 'disabled',
        'http': 'enabled',
        'imap': 'disabled',
        'ipfs': 'disabled',
        'ldap': 'disabled',
        'ldaps': 'disabled',
        'mqtt': 'disabled',
        'pop3': 'disabled',
        'rtmp': 'disabled',
        'rtsp': 'disabled',
        'smb': 'disabled',
        'smtp': 'disabled',
        'telnet': 'disabled',
        'tftp': 'disabled',
    }
)

nlohmann_json_dep = dependency('nlohmann_json')

sdl2_dep = dependency('sdl2',
    static: build_machine.system() == 'windows' or get_option('static_sdl'),
    default_options: {
        # See this overview: https://wiki.libsdl.org/SDL3/QuickReference
        # Also see SDL's meson_options.txt
        'test': false,
        'with_main': false,

        # Uninitialized subsystems (https://wiki.libsdl.org/SDL2/SDL_Init)
        'use_sensor': 'disabled',
        'use_haptic': 'disabled',
        'use_joystick': 'disabled',
        'use_joystick_dinput': 'disabled',
        'use_joystick_virtual': 'disabled',
        'use_joystick_wgi': 'disabled',
        'use_joystick_xinput': 'disabled',

        # Unused hidden subsystems (#define SDL_SUBSYSTEM_DISABLED)
        'use_cpuinfo': 'disabled', # https://wiki.libsdl.org/SDL2/CategoryCPUInfo
        'use_filesystem': 'disabled', # https://wiki.libsdl.org/SDL2/CategoryFilesystem
        'use_hidapi': 'disabled', # Bluetooth, https://wiki.libsdl.org/SDL2/CategoryHIDAPI
        'use_locale': 'disabled', # https://wiki.libsdl.org/SDL2/CategoryLocale
        'use_power': 'disabled', # https://wiki.libsdl.org/SDL2/CategoryPower
    }
)

zlib_ng_dep = dependency('zlib-ng', 
    static: true
)

minizip_ng_dep = dependency('minizip',
    static: true,
    default_options: {
        'bsd': 'disabled',
        'iconv': 'disabled',
        'tests': 'disabled',
        'bzip2': 'disabled',
        'lzma': 'disabled',
        'wzaes': 'disabled',
        'zlib': 'enabled', # requires zlib_ng_dep
        'zstd': 'disabled',
    }
)

deps += [gl_dep, libcurl_dep, zlib_ng_dep, minizip_ng_dep, nlohmann_json_dep, sdl2_dep]

data_files = custom_target(
    'data_files',
    build_by_default: false,
    build_always_stale: true,
    command: [
        python,
        files('copy_folder.py'),
        '@SOURCE_ROOT@/data/',
        '@BUILD_ROOT@',
        'false', # don't overwrite
    ],
    output: ['data_files_nothing'],
)

executable(
    'elma',
    elma_sources,
    data_files,
    include_directories: elma_inc,
    cpp_args: cpp_args,
    link_args: link_args,
    dependencies: deps,
    win_subsystem: win_subsystem,
)

clang_tidy = find_program('clang-tidy', 'clang-tidy-21', required: false)
lint_files = run_command('git', '-C', meson.project_source_root(), 'ls-files', '*.cpp', '*.c', 'include/*.h', check: false)
if clang_tidy.found() and lint_files.returncode() == 0
    clang_tidy_args = ['--allow-no-checks', '--warnings-as-errors=*', '-quiet', '--extra-arg=-xc++', '--extra-arg=-std=c++20', '-p', meson.project_build_root()]

    # clang-cl rejects the debug CRT together with -fsanitize=address, so
    # analyze with the release CRT (last /M flag wins). Appending extra args
    # also leaves /c unused, which must not count as a finding.
    if cpp.get_id() in ['msvc', 'clang-cl']
        clang_tidy_args += ['--extra-arg=/MD', '--extra-arg=-Qunused-arguments']
    endif

    # Homebrew clang-tidy doesn't know where the Xcode SDK lives
    if host_machine.system() == 'darwin'
        sdk_path = run_command('xcrun', '--show-sdk-path', check: false)
        if sdk_path.returncode() == 0
            clang_tidy_args += '--extra-arg=-isysroot' + sdk_path.stdout().strip()
        endif
    endif

    foreach f : lint_files.stdout().strip().split('\n')
        test(
            f,
            clang_tidy,
            args: clang_tidy_args + [meson.project_source_root() / f],
            suite: 'clang-tidy',
            timeout: 90,
        )
    endforeach
endif

# Test Suite

test_folder = 'test'

test(
    'test_settings_reset_keys()',
    python,
    args: [files(
        'tests/test_settings_reset_keys.py',
        'include/eol/settings.h',
        'src/eol/settings.cpp'
    )],
    suite: 'tests'
)

test_sources = base_sources + files(
    'tests/main.cpp',
    'tests/test_api_api.cpp',
    'tests/test_eol_checkpoint.cpp',
    'tests/test_eol_version.cpp',
    'tests/test_main.cpp',
    'tests/test_menu_play.cpp',
    'tests/test_update.cpp',
    'tests/test_util_util.cpp',
)

test_list = [
    'test_api_api_async_lgr_info',
    'test_eol_checkpoint_endpoint_pointers',
    'test_eol_checkpoint_save_load',
    'test_eol_version',
    'test_main_internal_error',
    'test_menu_play_format_rec_name',
    'test_menu_play_update_top_ten',
    'test_update_update_invalid_new',
    'test_update_update_invalid_old',
    'test_update_update_valid',
    'test_util_util_text_parse_ascii_digit',
]

test_macro = ''
foreach test_name : test_list
    test_macro += 'TEST(' + test_name + ');'
endforeach

test_conf = configuration_data()
test_conf.set('MESON_TEST_LIST', test_macro)
test_conf.set('MESON_TEST_FOLDER', '"' + test_folder + '"')
test_header = configure_file(
    output: 'meson_test_list.h',
    configuration: test_conf,
)

test_data_files = custom_target(
    'test_data_files',
    build_by_default: false,
    build_always_stale: true,
    command: [
        python,
        files('copy_folder.py'),
        '@SOURCE_ROOT@/data/',
        '@BUILD_ROOT@/' + test_folder + '/',
        'false', # don't overwrite
    ],
    output: ['test_data_files_nothing'],
)

test_test_data_files = custom_target(
    'test_test_data_files',
    build_by_default: false,
    build_always_stale: true,
    command: [
        python,
        files('copy_folder.py'),
        '@SOURCE_ROOT@/tests/data/',
        '@BUILD_ROOT@/' + test_folder + '/',
        'true', # overwrite
    ],
    output: ['test_test_data_files_nothing'],
)

test_exec = executable(
    'tests',
    test_sources,
    test_header,
    test_data_files,
    test_test_data_files,
    include_directories: test_inc,
    cpp_args: cpp_args,
    link_args: link_args,
    dependencies: deps,
    win_subsystem: win_subsystem,
    build_by_default: false,
    build_subdir: 'test',
)

foreach test_name : test_list
    test(
        test_name,
        test_exec,
        args: [test_name],
        suite: 'tests',
    )
endforeach
