#!/usr/bin/env bash
set -euo pipefail

shell_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
exec make -C "$shell_dir/doomgeneric/doomgeneric" -f Makefile.64dem "$@"
