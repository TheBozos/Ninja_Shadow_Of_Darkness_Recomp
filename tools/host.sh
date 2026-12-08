# The host the scripts run on, sourced by tools/build_port.sh and the tests (after scratch= is set):
#   Windows (MSYS2 UCRT64 / Git Bash): programs end in .exe, MSYS2's UCRT64 tools first on PATH, TEMP and TMP in scratch;
#   Linux: no suffix, the system's tools.
#   exe      the programs' suffix (.exe or nothing)
#   python   the Python 3 to run the tools with (Windows: python, not the Store's python3 stub; Linux: python3)
case "$(uname -s)" in
  MINGW* | MSYS* | CYGWIN*)
    exe=.exe
    export TEMP="$(cygpath -w "$scratch/tmp")" TMP="$(cygpath -w "$scratch/tmp")"
    [ -d /c/msys64/ucrt64/bin ] && export PATH=/c/msys64/ucrt64/bin:$PATH
    python=$(command -v python || command -v python3)
    ;;
  *)
    exe=
    export TMPDIR="$scratch/tmp"
    python=$(command -v python3 || command -v python)
    ;;
esac
mkdir -p "$scratch/tmp"
