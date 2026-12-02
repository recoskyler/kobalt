#!/bin/bash
# Starts the in-container Docker daemon (privileged Docker-in-Docker), then
# runs the container command. Kobo/Android builds and the CI native runner
# start their own kobuild containers against this daemon.
set -euo pipefail

start_dockerd() {
    if sudo docker info > /dev/null 2>&1; then
        return
    fi
    # cgroup v2: move this process out of the root cgroup so nested
    # containers can enable controllers (same as moby's dind hack).
    if [[ -f /sys/fs/cgroup/cgroup.controllers ]]; then
        sudo sh -c 'mkdir -p /sys/fs/cgroup/init \
            && xargs -rn1 < /sys/fs/cgroup/cgroup.procs > /sys/fs/cgroup/init/cgroup.procs 2>/dev/null || true; \
            sed -e "s/ / +/g" -e "s/^/+/" < /sys/fs/cgroup/cgroup.controllers \
                > /sys/fs/cgroup/cgroup.subtree_control 2>/dev/null || true'
    fi
    sudo sh -c 'nohup dockerd --storage-driver=overlay2 > /var/log/dockerd.log 2>&1 &'
    for _ in $(seq 1 60); do
        if sudo docker info > /dev/null 2>&1; then
            sudo chgrp docker /var/run/docker.sock
            return
        fi
        sleep 1
    done
    echo "dockerd failed to start; see /var/log/dockerd.log" >&2
    sudo tail -n 40 /var/log/dockerd.log >&2 || true
    exit 1
}

start_dockerd
exec "$@"
