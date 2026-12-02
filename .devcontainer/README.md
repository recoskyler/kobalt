# Kobalt devcontainer

Linux development container for Kobalt. It is based on the pinned kobuild Linux SDK that CI uses (`sh platforms/sdk-image.sh linux`): Ubuntu 24.04, Qt 6.11.3 in `/opt/Qt/6.11.3/linux`, GCC 13, CMake, Ninja, LLD and ccache. It adds:

- privileged Docker-in-Docker, so `platforms/kobo/build.sh`, `platforms/android/build.sh` and `platforms/ci/native-tests.sh` can start their kobuild containers
- clang-format 21 and clangd 21
- Xpra with the HTML5 client, to open the desktop app in a browser
- Node.js, Claude Code, and the `mattpocock-skills` Claude plugin

## Files

| File | Purpose |
| --- | --- |
| `Dockerfile` | Image. Keep the `KOBUILD_LINUX` digest in sync with `platforms/sdk-image.sh linux`. |
| `compose.yml` | Service, privileged mode, volumes, Xpra port. |
| `devcontainer.json` | Tells VS Code or the devcontainer CLI to use the compose service. |
| `entrypoint.sh` | Starts `dockerd` inside the container. |
| `post-create.sh` | Installs the plugin, sets Git options, pre-pulls the qt5, qt6 and linux SDK images. |
| `xpra-start.sh` | `kobalt-xpra start|stop|status`. |

Volumes: `home` keeps `/home/ubuntu` (Claude login, plugins, shell history). `docker-data` keeps the inner Docker images, so the SDK images are pulled only once. The repository is bind-mounted at `/workspace`. `build/`, including the shared dependency cache, lives there and persists on the host.

## Start

VS Code: **Dev Containers: Reopen in Container**.

CLI without VS Code:

```sh
cd .devcontainer
docker compose up -d --build
docker exec kobalt_app_dev devcontainer-post-create   # first time only
docker exec -it kobalt_app_dev bash
```

## Build and test (inside)

```sh
cd platforms/desktop
cmake --preset linux
cmake --build --preset linux
cmake --build --preset linux-light-tests && ctest --preset linux-light
cmake --build --preset linux-tests && ctest --preset linux -L engine
```

Kobo, from the repository root:

```sh
bash platforms/kobo/build.sh qt6 --check
bash platforms/kobo/build.sh qt6
```

## Run the app in a browser

```sh
kobalt-xpra start
build/desktop-linux/Kobalt /path/to/book.kepub.epub &
```

Open <http://localhost:14500>. The port is bound to `127.0.0.1` on the host only.
