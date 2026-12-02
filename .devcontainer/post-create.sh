#!/bin/bash
# One-time setup after the container is created. Safe to re-run.
set -euo pipefail
cd /workspace

# Claude Code: the home volume may predate the image's install.
if ! command -v claude > /dev/null 2>&1; then
    curl -fsSL https://claude.ai/install.sh | bash
fi

# Matt Pocock's skills plugin from the official marketplace.
if ! claude plugin list 2>/dev/null | grep -q mattpocock-skills; then
    claude plugin marketplace add anthropics/claude-plugins-official 2>/dev/null || true
    claude plugin install mattpocock-skills@claude-plugins-official \
        || echo "warning: plugin install failed; run it again after 'claude' login" >&2
fi

git config --global --add safe.directory /workspace
git config blame.ignoreRevsFile .git-blame-ignore-revs

# Pre-pull the pinned kobuild SDK images into the DinD daemon (the
# docker-data volume keeps them). Kobo/Android scripts never pull.
for sdk in qt5 qt6 linux; do
    image=$(sh platforms/sdk-image.sh "$sdk")
    docker image inspect "$image" > /dev/null 2>&1 || docker pull "$image" \
        || echo "warning: could not pull $sdk image" >&2
done

echo "Kobalt devcontainer ready. See .devcontainer/README.md."
