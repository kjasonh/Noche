cmake_minimum_required(VERSION 3.15)
project(noche CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# src/ 아래 모든 .cpp 파일을 재귀적으로 수집
# (지금 있는 lexer/, parser/, semantic/, interpreter/ 폴더 구조 그대로 인식됨)
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")

add_executable(noche ${SOURCES})

# #include "lexer/token.h" 처럼 쓰는 상대경로가 include/ 기준으로 풀리도록 설정
target_include_directories(noche PRIVATE include)
