#!/usr/bin/env bash
# Shared package setup for the build, guard and test runners.
set -euo pipefail
wget --timeout=30 --tries=3 -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | sudo tee /etc/apt/trusted.gpg.d/apt.llvm.org.asc > /dev/null
echo 'deb http://apt.llvm.org/noble/ llvm-toolchain-noble-23 main' | sudo tee /etc/apt/sources.list.d/llvm-23.list
sudo rm -f /etc/apt/sources.list.d/microsoft-prod.list /etc/apt/sources.list.d/microsoft-prod.sources
# Bound each attempt so all three fit within the workflow's 20-minute step.
# Kill the privileged process group too, avoiding a lingering apt lock.
apt_retry() {
  local attempt
  for attempt in 1 2 3; do
    if sudo timeout --kill-after=10s 150s apt-get \
        -o Acquire::http::Timeout=30 -o Acquire::https::Timeout=30 \
        -o Acquire::Retries=1 "$@"; then
      return 0
    fi
    echo "apt attempt $attempt failed: $*" >&2
  done
  return 1
}
apt_retry update
packages=(python3-yaml gcc-multilib clang-23 llvm-23 zstd libgmp-dev libmpfr-dev libxml2-dev libzstd-dev zlib1g-dev)
if [ "${1:-runtime}" = build ]; then
  packages+=(ninja-build ccache lld-23 llvm-23-dev libpolly-23-dev)
fi
apt_retry install -y "${packages[@]}"
