/*
 * DatabaseConnector - MySQL Integration
 * Handles connection and query execution via MySQL Connector/C++
 */
#pragma once

#include "types.h"
#include <string>
#include <mysql_connection.h>
#include <mysql_driver.h>
#include <cppconn/statement.h>
#include <cppconn/resultset.h>
#include <cppconn/metadata.h>

/// Manages MySQL database connections and query execution
class DatabaseConnector {
public:
    /// Constructor - establishes database connection
    /// @param host MySQL server hostname or IP
    /// @param user database username
    /// @param password database password
    /// @param database database name
    DatabaseConnector(const std::string& host, const std::string& user, 
                     const std::string& password, const std::string& database);
    ~DatabaseConnector();
    
    /// Execute SQL query and return results
    /// @param sql SQL statement to execute
    /// @return ResultSet with rows or error information
    ResultSet execute(const std::string& sql);
    
    /// Check if database connection is active
    /// @return true if connected, false otherwise
    bool isConnected() const;
    
private:
    std::string m_host, m_user, m_password, m_database;
    sql::Driver* m_driver;
    sql::Connection* m_connection;
    
    void connect();
};
