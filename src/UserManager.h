#pragma once

#include "types.h"
#include <string>
#include <map>

/// Manages user authentication and validation
class UserManager {
public:
    /// Constructor - loads users from file
    /// @param usersFile path to users.txt configuration file
    /// @throws std::runtime_error if file cannot be opened
    UserManager(const std::string& usersFile);
    
    /// Destructor - std library containers handle cleanup
    ~UserManager() = default;
    
    /// Validate if user exists and is active
    /// @param username the username to validate
    /// @return User object if valid
    /// @throws std::runtime_error if user not found or inactive
    User validateUser(const std::string& username);
    
    /// Load users from configuration file
    /// @return true if users loaded successfully
    /// @throws std::runtime_error if file cannot be opened
    bool loadUsers();
    
private:
    std::string m_usersFile;              // Path to users.txt
    std::map<std::string, User> m_users;  // Username -> User mapping
};
