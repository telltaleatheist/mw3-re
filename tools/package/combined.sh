#!/bin/bash
# The kit's now (DEPLOY.md, 4): this only starts it, from the hub's folder.
cd "$(dirname "$0")/../.." && exec extern/re-kit/tools/package/combined.sh "$@"
