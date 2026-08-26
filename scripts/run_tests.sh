#!/usr/bin/env bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
VENV_PATH="${PROJECT_DIR}/../lerobot_venv"

if [ -f "${VENV_PATH}/bin/python3" ]; then
    PYTHON_BIN="${VENV_PATH}/bin/python3"
    PYTEST_BIN="${VENV_PATH}/bin/pytest"
else
    PYTHON_BIN="python3"
    PYTEST_BIN="pytest"
fi

export PYTHONPATH="${PROJECT_DIR}/python:${PYTHONPATH}"

echo "=================================================================="
echo " Running C++ Unit Tests"
echo "=================================================================="
cd "${PROJECT_DIR}/build"
ctest --output-on-failure

echo "=================================================================="
echo " Running Python Integration Tests"
echo "=================================================================="
cd "${PROJECT_DIR}"
"${PYTHON_BIN}" tests/python/test_zero_copy.py
"${PYTHON_BIN}" tests/python/test_pytorch_integration.py
"${PYTHON_BIN}" tests/python/test_ring_buffer_overwrite.py
"${PYTHON_BIN}" tests/python/test_crash_recovery.py

if command -v "${PYTEST_BIN}" &> /dev/null; then
    "${PYTEST_BIN}" tests/python
fi

echo "=================================================================="
echo " All C++ and Python Tests Passed Successfully!"
echo "=================================================================="
