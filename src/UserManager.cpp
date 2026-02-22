/*
 * UserManager - User Authentication
 * Loads users from config and validates access requests
 */
#include "UserManager.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

UserManager::UserManager(const std::string& usersFile)
    : m_usersFile(usersFile) {
    loadUsers();
}

bool UserManager::loadUsers() {
    std::ifstream file(m_usersFile);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open users file: " + m_usersFile);
    }
    
    std::string line;
    bool isHeader = true;
    
    while (std::getline(file, line)) {
        // Skip header and empty lines
        if (isHeader || line.empty()) {
            isHeader = false;
            continue;
        }
        
        // Parse: username,active
        std::stringstream ss(line);
        std::string username, activeStr;
        
        if (std::getline(ss, username, ',') && std::getline(ss, activeStr)) {
            // Trim whitespace and line ending characters from values
            username.erase(0, username.find_first_not_of(" \t\r\n"));
            username.erase(username.find_last_not_of(" \t\r\n") + 1);
            activeStr.erase(0, activeStr.find_first_not_of(" \t\r\n"));
            activeStr.erase(activeStr.find_last_not_of(" \t\r\n") + 1);
            
            User user;
            user.username = username;
            user.active = (activeStr == "1");
            m_users[username] = user;
        }
    }
    
    file.close();
    return !m_users.empty();
}

User UserManager::validateUser(const std::string& username) {
    auto it = m_users.find(username);
    
    if (it == m_users.end()) {
        throw std::runtime_error("User not found: " + username);
    }
    
    if (!it->second.active) {
        throw std::runtime_error("User is inactive: " + username);
    }
    
    return it->second;
}
