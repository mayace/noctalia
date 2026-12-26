# Develop and deploy Noctalia on Arch Linux

Run these commands from the repository root in a terminal inside the Umbriel session you want to test. Install the [Arch build dependencies](BUILDING.md#arch) first.

For development, run Noctalia directly from the checkout. Unlike Umbriel, Noctalia is a shell inside the Wayland session. You can switch builds without installing anything, restarting Umbriel, or logging out.

## Build and test

On the `custom` branch, keep your installed shell running during compilation. Use `build-custom/` for development, testing and deployment. The first build configures a standard debug build (no optimization or LTO, tests enabled, warnings as errors). An existing custom release cache is reconfigured in place, triggering a one-time rebuild.

```sh
just custom-build
just custom-test                    # Builds first if necessary, then runs all tests
just custom-test plugin_manifest    # Or select tests by name
```

## Switch to the debug shell

Noctalia allows one instance per Wayland display. Keep a terminal open while switching: the bar, dock, and launcher disappear when the shell stops.

If you started Noctalia in a terminal, press `Ctrl+C` there. Otherwise, find the process holding the lock for **this display**:

```sh
lock="$XDG_RUNTIME_DIR/noctalia-${WAYLAND_DISPLAY:-wayland-0}.lock"
lslocks --notruncate -n -o PID,PATH | awk -v lock="$lock" '$2 == lock'
```

If no row appears, don't guess a PID. Try `just custom-dev` first. If a row appears, use the PID in the first column:

- **Umbriel autostart or manual launch:** run `kill -TERM <PID>`, replacing `<PID>` with the number shown. Avoid `killall noctalia`: it can stop your other sessions too.
- **Systemd user service:** check `systemctl --user show noctalia.service -p MainPID`. Only if it matches the lock holder, run `systemctl --user stop noctalia.service`. Stopping the service can also stop applications launched inside its unit.

Once the shell exits, start the debug build:

```sh
just custom-dev
```

After editing code, press `Ctrl+C` and repeat `just custom-dev`. It rebuilds changed files before launching `./build-custom/noctalia`. If you see `noctalia is already running`, check the lock holder again. Don't delete the lock file: its presence alone doesn't mean the shell is running.

## Return to the installed shell

Press `Ctrl+C` to stop the debug build. If you stopped the systemd service, run `systemctl --user start noctalia.service`. Otherwise, use `just custom-run` for the installed custom shell or `/usr/bin/noctalia` for the stock package.

This workflow leaves your Umbriel autostart settings unchanged.

## Optional upstream builds

The upstream `just build`, `just test` and `just run` still default to `build-debug/`. They do not reuse `build-custom/`. Only use these or the following release commands when you want a separate build:

```sh
just build release
just run release  # Stop the current shell first, as above
```

## Install the same debug build in `/opt`

Reserve `/opt/noctalia-custom/` for this build. It leaves `/usr/bin/noctalia` and your autostart settings unchanged. Both binaries still use the same user configuration and plugins.

Run `just` as your normal user. Only installation and removal request `sudo`.

```sh
just custom-build    # Optional: compile without installing
just custom-install  # First install or incremental update (includes the build)
```

`custom-install` checks for changes, then installs without rebuilding again. With unchanged inputs, it installs the same shell you ran with `just custom-dev`. Keep `build-custom/` for incremental updates and removal. Do not use `just build custom`: the upstream recipe can configure a different prefix or change the test settings.

Stop the current shell as described under “Switch to the debug shell”, then run:

```sh
just custom-run      # Runs /opt/noctalia-custom/bin/noctalia without rebuilding
```

To switch back, stop the custom shell and follow “Return to the installed shell”.

### Future updates and separate builds

After editing code or merging upstream into `custom`, run `just custom-install` again. Ninja rebuilds affected targets and Meson installs missing or newer files. Restart the shell with `just custom-run` to load the update. No new recipe or manual setup is needed for each change.

For a compiler change or a clean rebuild, stop the custom shell first:

```sh
just custom-uninstall
just clean custom     # Deletes the build cache, not your user settings
just custom-install
```

To keep a second variant alongside this one, give it **both** a separate build directory and a separate prefix. For example, run these commands from the variant's checkout:

```sh
# Once per variant:
meson setup build-experimental --prefix=/opt/noctalia-experimental \
    --buildtype=release -Dcpp_std=c++23 -Db_lto=true -Dtests=auto

# First install and future updates:
meson compile -C build-experimental noctalia noctalia-pam-helper
sudo meson install -C build-experimental --no-rebuild --only-changed
```

Launch `/opt/noctalia-experimental/bin/noctalia` after stopping the other shell. The `custom-*` recipes always target the original custom build, not this variant.

## Optional system-wide installation

The default prefix is `/usr/local`. A manual install is not tracked by pacman and may take precedence over `/usr/bin/noctalia` when launching by name. Skip this step if you only want to test the checkout.

```sh
just build release
sudo just install release
```

Keep `build-release/` for removal. Stop the manually installed shell before uninstalling:

```sh
sudo just uninstall release
```
