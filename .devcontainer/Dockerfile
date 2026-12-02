# Kobalt development container.
# Base: the pinned kobuild Linux SDK that CI uses for the native suite
# (Ubuntu 24.04, Qt 6.11.3 in /opt/Qt, GCC 13, CMake, Ninja, LLD, ccache).
# Keep this digest in sync with `sh platforms/sdk-image.sh linux`.
ARG KOBUILD_LINUX=ghcr.io/nicoverbruggen/kobuild@sha256:c08fdbb1a2bdb2878f32b1f985061ad2cb6bc9334872dda10296cb733f8834fe
FROM ${KOBUILD_LINUX}

ARG USERNAME=ubuntu
ARG NODE_MAJOR=24
ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8

# Base tools, Docker-in-Docker, Qt xcb runtime libraries for GUI via Xpra.
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl gnupg lsb-release sudo less vim nano \
        git git-lfs openssh-client gh ripgrep fd-find jq tree tmux \
        make patch pkg-config unzip zip xz-utils file \
        gdb valgrind util-linux iproute2 procps psmisc \
        libpng-dev zlib1g-dev \
        docker.io docker-buildx docker-compose-v2 iptables fuse-overlayfs \
        libxkbcommon-x11-0 libxcb-cursor0 libxcb-icccm4 libxcb-util1 libxcb-image0 \
        libxcb-keysyms1 libxcb-render0 libxcb-render-util0 libxcb-shape0 libxcb-xkb1 \
        libxcb-randr0 libxcb-xfixes0 libxcb-sync1 libxcb-shm0 libxcb-xinerama0 \
        libgl1 libegl1 libfontconfig1 libdbus-1-3 \
        fonts-dejavu-core fonts-noto-core \
    && rm -rf /var/lib/apt/lists/*

# clang-format 21 (doc/building.md: format with clang-format 21) and clangd.
RUN curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key -o /usr/share/keyrings/llvm.asc \
    && echo "deb [signed-by=/usr/share/keyrings/llvm.asc] https://apt.llvm.org/noble/ llvm-toolchain-noble-21 main" \
        > /etc/apt/sources.list.d/llvm.list \
    && apt-get update && apt-get install -y --no-install-recommends clang-format-21 clangd-21 \
    && update-alternatives --install /usr/bin/clang-format clang-format /usr/bin/clang-format-21 100 \
    && update-alternatives --install /usr/bin/clangd clangd /usr/bin/clangd-21 100 \
    && rm -rf /var/lib/apt/lists/*

# Xpra + HTML5 client: open the desktop Kobalt window in a browser.
RUN curl -fsSL https://xpra.org/xpra.asc -o /usr/share/keyrings/xpra.asc \
    && curl -fsSL https://raw.githubusercontent.com/Xpra-org/xpra/master/packaging/repos/noble/xpra.sources \
        -o /etc/apt/sources.list.d/xpra.sources \
    && apt-get update && apt-get install -y --no-install-recommends \
        xpra xpra-x11 xpra-html5 xvfb xauth dbus-x11 \
    && rm -rf /var/lib/apt/lists/*

# Node.js (for Claude Code tooling, MCP servers, devcontainer CLI).
RUN curl -fsSL https://deb.nodesource.com/setup_${NODE_MAJOR}.x | bash - \
    && apt-get install -y --no-install-recommends nodejs \
    && rm -rf /var/lib/apt/lists/*

# Non-root user (UID 1000 matches the Bazzite host user, so bind-mounted
# build outputs keep host ownership). Docker group for DinD.
RUN usermod -aG docker ${USERNAME} \
    && echo "${USERNAME} ALL=(ALL) NOPASSWD:ALL" > /etc/sudoers.d/${USERNAME} \
    && chmod 0440 /etc/sudoers.d/${USERNAME} \
    && mkdir -p /run/xpra /var/lib/docker \
    && chown ${USERNAME}:${USERNAME} /run/xpra

COPY --chmod=0755 entrypoint.sh /usr/local/bin/devcontainer-entrypoint
COPY --chmod=0755 post-create.sh /usr/local/bin/devcontainer-post-create
COPY --chmod=0755 xpra-start.sh /usr/local/bin/kobalt-xpra

USER ${USERNAME}
ENV HOME=/home/${USERNAME} \
    PATH=/home/${USERNAME}/.local/bin:/opt/Qt/6.11.3/linux/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    CMAKE_PREFIX_PATH=/opt/Qt/6.11.3/linux \
    QT_PATH=/opt/Qt/6.11.3/linux \
    DISPLAY=:100

# Claude Code native installer (lands in ~/.local/bin). The home volume
# keeps it and its plugins across rebuilds; post-create reinstalls if missing.
RUN curl -fsSL https://claude.ai/install.sh | bash

WORKDIR /workspace
ENTRYPOINT ["/usr/local/bin/devcontainer-entrypoint"]
CMD ["sleep", "infinity"]
