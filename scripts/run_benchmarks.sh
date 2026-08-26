#!/usr/bin/env bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
VENV_PATH="${PROJECT_DIR}/../lerobot_venv"

if [ -f "${VENV_PATH}/bin/python3" ]; then
    PYTHON_BIN="${VENV_PATH}/bin/python3"
else
    PYTHON_BIN="python3"
fi

export PYTHONPATH="${PROJECT_DIR}/python:${PYTHONPATH}"

echo "=================================================================="
echo " Running C++ High-Resolution Latency & Throughput Benchmark"
echo "=================================================================="
"${PROJECT_DIR}/build/bench_throughput"

echo "=================================================================="
echo " Running Python PyTorch Zero-Copy Benchmark"
echo "=================================================================="
"${PYTHON_BIN}" "${PROJECT_DIR}/benchmarks/python/bench_python_ingestion.py"

echo "=================================================================="
echo " Running End-to-End LeRobot Multi-Modal Pipeline Benchmark"
echo "=================================================================="
"${PYTHON_BIN}" "${PROJECT_DIR}/benchmarks/python/bench_end_to_end.py"
