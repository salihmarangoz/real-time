#!/bin/bash
# Build simulator, mesher and packer. Needs libzstd-dev, g++, and NVIDIA's compiler and CUDA runtime from PyPI in a venv (from the project folder):
#   python3 -m venv work/venv-fluid && work/venv-fluid/bin/pip install "nvidia-cuda-"{nvcc,crt,runtime,cccl}"==13.0.*" "nvidia-nvvm==13.0.*" numpy scipy zstandard pillow
set -e
cd "$(dirname "$0")"; W=../../work/fluid; mkdir -p $W/bin
N=$(echo ../../work/venv-fluid/lib/python3*/site-packages/nvidia/cu13); C=${CUDA:-$N}
# glibc 2.43 declares rsqrt/rsqrtf noexcept, this nvcc doesn't: patch the header in the venv
sed -i -E 's/^(extern .* rsqrtf?\((double|float) x\));/\1 noexcept(true);/' $N/include/crt/math_functions.h
if [ sim.cu -nt $W/bin/sim ]; then
  $N/bin/nvcc -O3 -std=c++20 -arch=native --expt-relaxed-constexpr -I$C/include -L$C/lib sim.cu -o $W/bin/sim -lzstd
fi
M=../../third_party/meshoptimizer
if [ mesh.cu -nt $W/bin/mesh ] || [ coarsen.h -nt $W/bin/mesh ]; then
  g++ -O3 -march=native -c -I$M $M/allocator.cpp $M/vertexcodec.cpp $M/indexcodec.cpp $M/vcacheoptimizer.cpp $M/vfetchoptimizer.cpp
  ar rcs $W/bin/libmeshopt.a *.o; rm -f *.o
  $N/bin/nvcc -O3 -std=c++20 -arch=native --expt-relaxed-constexpr -I$C/include -L$C/lib mesh.cu $W/bin/libmeshopt.a -o $W/bin/mesh -lzstd
fi
if [ pack.cpp -nt $W/bin/pack ] || [ ../../src/core/meshseq.h -nt $W/bin/pack ]; then g++ -O3 -march=native -std=c++20 -Wall pack.cpp $W/bin/libmeshopt.a -o $W/bin/pack; fi
ls -la $W/bin
