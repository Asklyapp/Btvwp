#!/bin/sh
# wrapper: same as "make"
cd "$(dirname "$0")" && make "$@"
