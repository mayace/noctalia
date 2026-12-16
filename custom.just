# Keep the optimized custom build independent of the upstream debug/release recipes.
custom-build:
    #!/usr/bin/env bash
    set -euo pipefail
    if [[ ! -f build-custom/build.ninja ]]; then
        meson setup build-custom --prefix=/opt/noctalia-custom --buildtype=release \
            -Dcpp_std={{cpp-std}} -Db_lto=true -Dtests=auto
    fi
    just _check-custom-prefix
    meson compile -C build-custom noctalia noctalia-pam-helper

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
