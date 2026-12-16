#!/usr/bin/env bash
# Shared package setup for the build, guard and test runners.
set -euo pipefail
wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | sudo tee /etc/apt/trusted.gpg.d/apt.llvm.org.asc > /dev/null
echo 'deb http://apt.llvm.org/noble/ llvm-toolchain-noble-23 main' | sudo tee /etc/apt/sources.list.d/llvm-23.list
sudo rm -f /etc/apt/sources.list.d/microsoft-prod.list /etc/apt/sources.list.d/microsoft-prod.sources
sudo apt-get update
packages=(python3-yaml gcc-multilib clang-23 llvm-23 zstd libgmp-dev libmpfr-dev libxml2-dev libzstd-dev zlib1g-dev)
if [ "${1:-runtime}" = build ]; then
  packages+=(ninja-build ccache lld-23 llvm-23-dev libpolly-23-dev)
fi
sudo apt-get install -y "${packages[@]}"
