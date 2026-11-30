cmake_minimum_required(VERSION 3.16)

# 只构建。不要执行 idf.py flash / erase-flash / erase_region。
# 那些命令会改写 bootloader、分区表或应用区，本工程没有现场分区读数。
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(yizhuxiang)
