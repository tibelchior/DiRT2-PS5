# Profile-guided optimisation (tools/pgo.sh), sourced by the build scripts. PGO is empty,
# "record" (a title that counts which code runs) or "use" (optimise from PGO_PROFILE).
case ${PGO:-} in
    "") PGO_CFLAGS= ;;
    # No value profiling: its data needs a runtime the title does not carry.
    record) PGO_CFLAGS="-fprofile-generate -mllvm -disable-vp" ;;
    use)
        [ -f "${PGO_PROFILE:-}" ] || { echo "PGO=use needs PGO_PROFILE (a .profdata file)" >&2; exit 2; }
        PGO_CFLAGS="-fprofile-use=$PGO_PROFILE -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date" ;;
    *) echo "PGO must be empty, record or use (got '$PGO')" >&2; exit 2 ;;
esac
export PGO_CFLAGS
