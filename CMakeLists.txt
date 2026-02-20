cmake_minimum_required(VERSION 3.10)
project(sql-proxy)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MySQL Connector/C++ library (installed via libmysqlcppconn-dev)
find_library(MYSQLCPPCONN mysqlcppconn)
if(NOT MYSQLCPPCONN)
    message(FATAL_ERROR "MySQL Connector/C++ library not found")
endif()

add_executable(sql-proxy
	src/main.cpp
	src/SQLParser.cpp
	src/PolicyEngine.cpp
	src/UserManager.cpp
	src/DatabaseConnector.cpp
	src/Classifier.cpp
	src/AuditLogger.cpp
)

target_link_libraries(sql-proxy PRIVATE ${MYSQLCPPCONN})
target_include_directories(sql-proxy PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Test executable for component verification
add_executable(test_components
	src/test_components.cpp
	src/SQLParser.cpp
	src/PolicyEngine.cpp
	src/UserManager.cpp
	src/DatabaseConnector.cpp
	src/Classifier.cpp
	src/AuditLogger.cpp
)

target_link_libraries(test_components PRIVATE ${MYSQLCPPCONN})
target_include_directories(test_components PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
