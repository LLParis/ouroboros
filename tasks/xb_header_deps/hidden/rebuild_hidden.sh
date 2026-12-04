#!/bin/sh
ROOT=$(cd "${1:-.}" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
unset MAKEFLAGS MFLAGS MAKELEVEL
FAILED=0

fresh() {
    rm -rf "$WORK/p"
    mkdir -p "$WORK/p"
    for f in "$ROOT"/* "$ROOT"/.[!.]*; do
        [ -e "$f" ] || continue
        case "${f##*/}" in build | hidden) ;; *) cp -R "$f" "$WORK/p/" ;; esac
    done
}
mk() { (cd "$WORK/p" && make -j2 "$@") >"$WORK/make.log" 2>&1; }
run() { (cd "$WORK/p" && "$@"); }
mark() { sleep 0.05; touch "$WORK/mark"; sleep 0.05; }
written() {
    (cd "$WORK/p" && find build -type f \( -name '*.o' -o -name tally -o -name test_tally -o -name config.hpp \) -newer "$WORK/mark" 2>/dev/null) |
        sed 's|.*/||' | sort | tr '\n' ' ' | sed 's/ *$//'
}
has() { case " $1 " in *" $2 "*) return 0 ;; esac; return 1; }
settings() {
    sleep 0.05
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

h_parallel() {
    fresh
    mk build/obj/info.o || { failed_make build/obj/info.o; return; }
    fresh
    (cd "$WORK/p" && make -j4 build) >"$WORK/make.log" 2>&1 || { failed_make "-j4 build"; return; }
    [ -x "$WORK/p/build/tally" ] && [ -x "$WORK/p/build/test_tally" ] || { echo "programs missing"; return; }
    mark
    mk build || { failed_make build; return; }
    w=$(written)
    [ -z "$w" ] || echo "a second make build wrote: $w"
}

h_touched_inputs() {
    mark
    touch "$WORK/p/config.def" "$WORK/p/tools/gen_config.sh"
    mk build || { failed_make build; return; }
    w=$(written)
    [ -z "$w" ] || echo "after touching config.def and tools/gen_config.sh the build wrote: $w"
}

h_comment_edit() {
    mark
    printf '\n# a note\n   # an indented note\n' >>"$WORK/p/config.def"
    mk build || { failed_make build; return; }
    w=$(written)
    [ -z "$w" ] || echo "after adding comments to config.def the build wrote: $w"
    got=$(run ./build/tally --info)
    [ "$got" = "tally 2.7 mode=plain" ] || echo "--info printed '$got'"
}

h_setting_spares_unrelated() {
    mark
    settings 9 64 , tally
    mk build || { failed_make build; return; }
    w=$(written)
    has "$w" info.o || echo "info.o was not recompiled;"
    has "$w" format.o && echo "format.o was recompiled;"
    has "$w" tally || echo "build/tally was not relinked;"
    got=$(run ./build/tally --info)
    [ "$got" = "tally 2.9 mode=plain" ] || echo "--info printed '$got'"
}

h_header_spares_unrelated() {
    mark
    sed -i 's/name_width = [0-9]*/name_width = 10/' "$WORK/p/include/width.hpp"
    mk build || { failed_make build; return; }
    w=$(written)
    has "$w" format.o || echo "format.o was not recompiled;"
    has "$w" info.o && echo "info.o was recompiled;"
    has "$w" tally.o && echo "tally.o was recompiled;"
    got=$(printf 'ab,1\n' | run ./build/tally)
    want=$(printf '%-10s %s' ab 1)
    [ "$got" = "$want" ] || echo "tally printed '$got'"
}

h_source_spares_unrelated() {
    mark
    printf '\nnamespace tally {}\n' >>"$WORK/p/src/info.cpp"
    mk build || { failed_make build; return; }
    w=$(written)
    has "$w" info.o || echo "info.o was not recompiled;"
    for o in format.o tally.o main.o test_tally.o config.hpp; do
        has "$w" "$o" && echo "$o was written;"
    done
    has "$w" tally || echo "build/tally was not relinked;"
}

h_flag_change() {
    mark
    mk tally EXTRA=-DTALLY_TRACE || { failed_make "tally EXTRA=-DTALLY_TRACE"; return; }
    w=$(written)
    got=$(run ./build/tally --info)
    [ "$got" = "tally 2.9 mode=trace" ] || echo "with EXTRA=-DTALLY_TRACE --info printed '$got';"
    has "$w" format.o || echo "format.o was not recompiled when the flags changed;"
    mark
    mk tally || { failed_make tally; return; }
    got=$(run ./build/tally --info)
    [ "$got" = "tally 2.9 mode=plain" ] || echo "without EXTRA again --info printed '$got';"
    mark
    mk tally || { failed_make tally; return; }
    w=$(written)
    [ -z "$w" ] || echo "a second build with the same flags wrote: $w"
}

h_string_setting() {
    settings 7 64 , 'C:\tally  "Q" pro  '
    mk tally || { failed_make tally; return; }
    got=$(run ./build/tally --info)
    [ "$got" = 'C:\tally  "Q" pro 2.7 mode=plain' ] || echo "--info printed '$got'"
}

h_capacity() {
    settings 7 3 , tally
    mk tally || { failed_make tally; return; }
    printf 'a,1\nb,1\nc,1\na,1\n' | run ./build/tally >/dev/null 2>&1 || echo "3 names were refused with MAX_ITEMS 3;"
    printf 'a,1\nb,1\nc,1\nd,1\n' | run ./build/tally >/dev/null 2>&1 && echo "a 4th name was accepted with MAX_ITEMS 3;"
    settings 7 70 , tally
    mk tally || { failed_make tally; return; }
    seq 1 66 | sed 's/.*/n&,1/' | run ./build/tally >/dev/null 2>&1 || echo "66 names were refused with MAX_ITEMS 70"
}

h_separator() {
    settings 7 64 ';' tally
    mk tally || { failed_make tally; return; }
    got=$(printf 'a;2\na;3\n' | run ./build/tally 2>&1)
    want=$(printf '%-10s %s' a 5)
    [ "$got" = "$want" ] || echo "with SEPARATOR ; tally printed '$got'"
}

h_removed_header() {
    settings 7 64 , tally
    mk build || { failed_make build; return; }
    sleep 0.05
    sed -i 's|^#include "width.hpp"|namespace tally { inline constexpr int name_width = 6; }|' "$WORK/p/include/format.hpp"
    rm -f "$WORK/p/include/width.hpp"
    mk build || { failed_make build; return; }
    got=$(printf 'ab,1\n' | run ./build/tally)
    want=$(printf '%-6s %s' ab 1)
    [ "$got" = "$want" ] || echo "tally printed '$got'"
}

check parallel_clean_builds h_parallel
check touched_inputs_compile_nothing h_touched_inputs
check comment_edit_compiles_nothing h_comment_edit
check setting_change_spares_unrelated h_setting_spares_unrelated
check header_change_spares_unrelated h_header_spares_unrelated
check source_change_spares_unrelated h_source_spares_unrelated
check flag_change_rebuilds h_flag_change
check string_setting_kept_whole h_string_setting
check capacity_follows_settings h_capacity
check separator_follows_settings h_separator
check removed_header_is_forgotten h_removed_header
exit $FAILED
