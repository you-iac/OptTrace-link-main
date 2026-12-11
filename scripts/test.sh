#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PYTHON="${PYTHON:-python3}"

bash "$ROOT/scripts/build.sh" native

export LD_LIBRARY_PATH="$ROOT/sdk/build/bin:${LD_LIBRARY_PATH:-}"

if [[ -x "$ROOT/sdk/build/bin/otl_endpoint_test" ]]; then
  "$ROOT/sdk/build/bin/otl_endpoint_test"
fi
if [[ -x "$ROOT/sdk/build/bin/otl_example_c" ]]; then
  "$ROOT/sdk/build/bin/otl_example_c"
fi
if [[ -x "$ROOT/sdk/build/bin/otl_example_cpp" ]]; then
  "$ROOT/sdk/build/bin/otl_example_cpp"
fi
if [[ -x "$ROOT/sdk/build/bin/otl_huafei_frame_test" ]]; then
  "$ROOT/sdk/build/bin/otl_huafei_frame_test"
fi
if [[ -x "$ROOT/sdk/build/bin/otl_example_huafei_c" ]]; then
  "$ROOT/sdk/build/bin/otl_example_huafei_c"
fi
if [[ -x "$ROOT/sdk/build/bin/otl_example_huafei" ]]; then
  "$ROOT/sdk/build/bin/otl_example_huafei"
fi

export PYTHONPATH="$ROOT/sdk/python"
cd "$ROOT"
"$PYTHON" "$ROOT/sdk/examples/python/otl_demo.py"
"$PYTHON" "$ROOT/sdk/examples/python/huafei_demo.py"
"$PYTHON" -m unittest discover -s tests -v
