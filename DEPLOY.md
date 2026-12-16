# Develop and deploy Noctalia on Arch Linux

Run these commands from the repository root in a terminal inside the Umbriel session you want to test. Install the [Arch build dependencies](BUILDING.md#arch) first.

For development, run Noctalia directly from the checkout. Unlike Umbriel, Noctalia is a shell inside the Wayland session. You can switch builds without installing anything, restarting Umbriel, or logging out.

## Build and test

Keep your installed shell running during compilation. Debug is the default, and `just build` configures `build-debug/` on first use.

```sh
just build
just test  # Optional: build and run the unit tests
```

## Switch to the debug shell

Noctalia allows one instance per Wayland display. Keep a terminal open while switching: the bar, dock, and launcher disappear when the shell stops.

If you started Noctalia in a terminal, press `Ctrl+C` there. Otherwise, find the process holding the lock for **this display**:

```sh
lock="$XDG_RUNTIME_DIR/noctalia-${WAYLAND_DISPLAY:-wayland-0}.lock"
lslocks --notruncate -n -o PID,PATH | awk -v lock="$lock" '$2 == lock'
```

If no row appears, don't guess a PID. Try `just run` first. If a row appears, use the PID in the first column:

- **Umbriel autostart or manual launch:** run `kill -TERM <PID>`, replacing `<PID>` with the number shown. Avoid `killall noctalia`: it can stop your other sessions too.
- **Systemd user service:** check `systemctl --user show noctalia.service -p MainPID`. Only if it matches the lock holder, run `systemctl --user stop noctalia.service`. Stopping the service can also stop applications launched inside its unit.

Once the shell exits, start the debug build:

```sh
just run
```

After editing code, press `Ctrl+C` and repeat `just run`. It rebuilds changed files before launching `./build-debug/noctalia`. If you see `noctalia is already running`, check the lock holder again. Don't delete the lock file: its presence alone doesn't mean the shell is running.

## Return to the installed shell

Press `Ctrl+C` to stop the debug build. If you stopped the systemd service, run `systemctl --user start noctalia.service`. Otherwise, launch the installed binary directly:

```sh
/usr/bin/noctalia
```

This workflow leaves your Umbriel autostart settings unchanged.

## Release build

```sh
just build release
just run release  # Stop the current shell first, as above
```

## Custom release in `/opt` (recommended for the `custom` branch)

Reserve `/opt/noctalia-custom/` for this build. It leaves `/usr/bin/noctalia` and your autostart settings unchanged. Both binaries still use the same user configuration and plugins.

Run `just` as your normal user. Only installation and removal request `sudo`.

```sh
just custom-build    # Optional: compile without installing
just custom-install  # First install or incremental update (includes the build)
```

The first build configures `build-custom/` for release with LTO. Keep this directory for incremental updates and removal. Use `just custom-build`, not `just build custom`: the generic recipe would configure a debug build with a different prefix.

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
