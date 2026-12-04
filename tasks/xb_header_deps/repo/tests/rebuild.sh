#!/bin/sh
# Rebuild checks for the build rules at the top of the Makefile. The checks work on a
# copy of the project in a temporary directory, one after another, and each prints
# "PASS name" or "FAIL name: why". Exit status 0 when every check passed.

ROOT=$(cd "${1:-.}" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
unset MAKEFLAGS MFLAGS MAKELEVEL
FAILED=0

# A fresh copy of the project, without build output, in $WORK/p.
fresh() {
    rm -rf "$WORK/p"
    mkdir -p "$WORK/p"
    for f in "$ROOT"/* "$ROOT"/.[!.]*; do
        [ -e "$f" ] || continue
        case "${f##*/}" in build | hidden) ;; *) cp -R "$f" "$WORK/p/" ;; esac
    done
}
# make in the copy; the output goes to $WORK/make.log.
mk() { (cd "$WORK/p" && make -j2 "$@") >"$WORK/make.log" 2>&1; }
# Runs a command in the copy.
run() { (cd "$WORK/p" && "$@"); }
# mark remembers this moment; written lists the objects, programs and config.hpp
# written after the last mark.
mark() { sleep 0.05; touch "$WORK/mark"; sleep 0.05; }
written() {
    (cd "$WORK/p" && find build -type f \( -name '*.o' -o -name tally -o -name test_tally -o -name config.hpp \) -newer "$WORK/mark" 2>/dev/null) |
        sed 's|.*/||' | sort | tr '\n' ' ' | sed 's/ *$//'
}
# settings MINOR MAX_ITEMS SEPARATOR APP_NAME writes config.def in the copy.
settings() {
    cat >"$WORK/p/config.def" <<EOF
# tally settings
APP_NAME       string  $4
VERSION_MAJOR  int     2
VERSION_MINOR  int     $1
MAX_ITEMS      int     $2
SEPARATOR      char    $3
EOF
}
check() {
    why=$("$2" 2>&1)
    if [ -z "$why" ]; then
        echo "PASS $1"
    else
        printf 'FAIL %s: %s\n' "$1" "$(printf '%s' "$why" | tr '\n' ' ')"
        FAILED=1
    fi
}
failed_make() { printf 'make %s failed: %s' "$1" "$(grep -m1 -E 'error|\*\*\*' "$WORK/make.log")"; }

c_clean_build() {
    fresh
    mk tally || { failed_make tally; return; }
    got=$(run ./build/tally --info)
    [ "$got" = "tally 2.7 mode=plain" ] || echo "--info printed '$got'"
}

c_unchanged_build() {
    mark
    mk tally || { failed_make tally; return; }
    w=$(written)
    [ -z "$w" ] || echo "a build with nothing changed wrote: $w"
}

c_setting_change() {
    mark
    settings 8 64 , tally
    mk tally || { failed_make tally; return; }
    got=$(run ./build/tally --info)
    [ "$got" = "tally 2.8 mode=plain" ] || echo "after VERSION_MINOR became 8, --info printed '$got'"
}

c_header_change() {
    mark
    sed -i 's/name_width = [0-9]*/name_width = 12/' "$WORK/p/include/width.hpp"
    mk tally || { failed_make tally; return; }
    got=$(printf 'ab,1\nab,2\n' | run ./build/tally)
    want=$(printf '%-12s %s' ab 3)
    [ "$got" = "$want" ] || echo "after name_width became 12, tally printed '$got'"
}

c_extra_flags() {
    fresh
    mk tally EXTRA=-DTALLY_TRACE || { failed_make "tally EXTRA=-DTALLY_TRACE"; return; }
    got=$(run ./build/tally --info)
    [ "$got" = "tally 2.7 mode=trace" ] || echo "built with EXTRA=-DTALLY_TRACE, --info printed '$got'"
}

check clean_build_works c_clean_build
check unchanged_build_writes_nothing c_unchanged_build
check setting_change_reaches_program c_setting_change
check header_change_reaches_program c_header_change
check extra_reaches_compiles c_extra_flags
exit $FAILED
