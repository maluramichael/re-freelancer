#!/bin/sh
# Builds re-freelancer natively on Linux (docs/linux.md): the script of macOS, which takes the folders of the system it
# runs on. sh tools/build-linux.sh [-t [filter]]
exec sh "$(dirname "$0")/build-mac.sh" "$@"
