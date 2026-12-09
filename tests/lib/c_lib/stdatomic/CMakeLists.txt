# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(c11_stdatomic)

target_sources(app PRIVATE src/main.c)

# Clang warns about every atomic operation that ends up in a library call
target_cc_option(app PRIVATE -Wno-atomic-alignment)
