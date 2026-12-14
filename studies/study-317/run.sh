#!/bin/bash
set -eu
cd "$(dirname "$0")"
exec python3 tools/render.py 89b "$@"
