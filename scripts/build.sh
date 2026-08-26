#!/usr/bin/env bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

VENV_PATH="${PROJECT_DIR}/../lerobot_venv"

if [ -f "${VENV_PATH}/bin/python3" ]; then
    PYTHON_BIN="${VENV_PATH}/bin/python3"
    PIP_BIN="${VENV_PATH}/bin/pip"
else
    PYTHON_BIN="python3"
    PIP_BIN="pip"
fi

echo "=================================================================="
echo " Building LeRobot Zero-Copy Shared Memory IPC (C++20 & pybind11)"
echo "=================================================================="
echo "Python binary: ${PYTHON_BIN}"

cd "${PROJECT_DIR}"

PYBIND11_CMAKE_DIR=$("${PYTHON_BIN}" -c "import pybind11; print(pybind11.get_cmake_dir())")

mkdir -p build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON -DBUILD_BENCHMARKS=ON -DPython_EXECUTABLE="${PYTHON_BIN}" -Dpybind11_DIR="${PYBIND11_CMAKE_DIR}"
make -j$(nproc)

cd "${PROJECT_DIR}"
"${PIP_BIN}" install -e . --no-build-isolation || "${PYTHON_BIN}" setup.py build_ext --inplace

echo "=================================================================="
echo " Build Completed Successfully!"
echo "=================================================================="
