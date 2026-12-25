#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -e
cd "$(dirname "$0")/.."
gcc -O3 -Wall -Wno-unused -Ifirmware/src -Ifirmware/gen -o /tmp/rsi_test tests/rsi_test.c
/tmp/rsi_test
