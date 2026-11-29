#!/bin/sh
set -e

aclocal
autoheader
automake -c -a
autoconf
