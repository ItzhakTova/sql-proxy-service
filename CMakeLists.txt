cmake_minimum_required(VERSION 3.10)
project(sql-proxy)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MySQL Connector/C++ integration will be wired once the connector is installed.
find_package(MySQL REQUIRED)

add_executable(sql-proxy
	src/main.cpp
	src/SQLParser.cpp
	src/PolicyEngine.cpp
	src/UserManager.cpp
	src/DatabaseConnector.cpp
	src/Classifier.cpp
	src/AuditLogger.cpp
)

target_link_libraries(sql-proxy PRIVATE MySQL::MySQL)
target_include_directories(sql-proxy PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
