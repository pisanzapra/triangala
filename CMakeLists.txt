cmake_minimum_required(VERSION 3.10)
project(Triangala VERSION 1.0)

# C++17, -O2
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2")

# 2 kisilik TD ajani
add_executable(td_agent 3_TD-Version/hv2-mangala_td.cpp)
# egitilmis agirliklar build klasorune de kopyalansin
configure_file(3_TD-Version/hv2-weights.txt hv2-weights.txt COPYONLY)

# 3 kisilik triangala
add_executable(triangala 4_Triangala/triangala_final.cpp)
