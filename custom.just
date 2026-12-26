# Build the shell and PAM helper for development and installation.
custom-build: _configure-custom
    meson compile -C build-custom noctalia noctalia-pam-helper

# Migrate the old release cache once, without reconfiguring every incremental build.
_configure-custom:
    #!/usr/bin/env python3
    import json, pathlib, subprocess
    options = dict(buildtype='debug', cpp_std='{{cpp-std}}', b_lto='false', tests='enabled', werror='true')
    setup = ['meson', 'setup', 'build-custom']
    if pathlib.Path('build-custom/build.ninja').exists():
        subprocess.run(['just', '_check-custom-prefix'], check=True)
        current = json.loads(subprocess.check_output(['meson', 'introspect', '--buildoptions', 'build-custom']))
        values = {o['name']: str(o['value']).lower() for o in current}
        if options.items() <= values.items():
            raise SystemExit(0)
        setup.append('--reconfigure')
    else:
        setup.append('--prefix=/opt/noctalia-custom')
    subprocess.run(setup + [f'-D{k}={v}' for k, v in options.items()], check=True)
    subprocess.run(['just', '_check-custom-prefix'], check=True)

# Run all tests or pass specific Meson test names.
custom-test *args: custom-build
    meson test -C build-custom {{args}}

# Run the checkout without installing it.
custom-dev: custom-build
    ./build-custom/noctalia

# Refuse to deploy from a directory configured by e.g. `just build custom`.
_check-custom-prefix:
    #!/usr/bin/env python3
    import json, subprocess
    options = json.loads(subprocess.check_output(['meson', 'introspect', '--buildoptions', 'build-custom']))
    if not any(o['name'] == 'prefix' and o['value'] == '/opt/noctalia-custom' for o in options):
        raise SystemExit('Expected build-custom with prefix /opt/noctalia-custom')

custom-install: custom-build
    sudo meson install -C build-custom --no-rebuild --only-changed

custom-run:
    /opt/noctalia-custom/bin/noctalia

custom-uninstall: _check-custom-prefix
    # Refresh Meson's uninstall log: --only-changed omits previously installed files.
    sudo meson install -C build-custom --no-rebuild --dry-run --quiet
    sudo ninja -C build-custom uninstall
