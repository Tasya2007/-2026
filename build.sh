#!/bin/sh
# Сборка без CMake (macOS, Linux).
#   ./build.sh        – программа build/post
#   ./build.sh test   – программа, тесты build/post_tests и их запуск
set -e
cd "$(dirname "$0")"
CXX="${CXX:-c++}"
FLAGS="-std=c++20 -O2 -Wall -Wextra -IApp"
mkdir -p build

SOURCES=$(find App -name '*.cpp' ! -name main.cpp | sort)

echo "Сборка build/post"
$CXX $FLAGS App/main.cpp $SOURCES -o build/post

if [ "$1" = "test" ]; then
    echo "Сборка build/post_tests"
    $CXX $FLAGS -Itests tests/main.cpp tests/test_core.cpp tests/test_model.cpp \
        tests/test_data.cpp tests/test_services.cpp tests/test_ui.cpp \
        $SOURCES -o build/post_tests
    ./build/post_tests
fi
