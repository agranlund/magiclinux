#!/bin/bash
mkdir -p build
pushd build
mv magic-on-linux magic-on-linux-debug
cmake -DCMAKE_BUILD_TYPE=Release ..
make
popd

