/*
 * PolicyEngine Implementation
 * Loads and evaluates access control rules from config
 */
#include "PolicyEngine.h"
#include <fstream>
#include <sstream>
#include <algorithm>

PolicyEngine::PolicyEngine(const std::string& policiesFile)
    : m_policiesFile(policiesFile) {
    loadPolicies();
}

bool PolicyEngine::loadPolicies() {
    std::ifstream file(m_policiesFile);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open policies file: " + m_policiesFile);
    }
    
    std::string line;
    bool isHeader = true;
    
    while (std::getline(file, line)) {
        // Skip header and empty lines
        if (isHeader || line.empty()) {
            isHeader = false;
            continue;
        }
        
        // Parse: resource,user,action,specificity
        std::stringstream ss(line);
        std::string resource, user, action, specStr;
        
        if (std::getline(ss, resource, ',') && 
            std::getline(ss, user, ',') && 
            std::getline(ss, action, ',') && 
            std::getline(ss, specStr)) {
            
            // Trim line ending characters from all fields
            resource.erase(resource.find_last_not_of(" \t\r\n") + 1);
            user.erase(user.find_last_not_of(" \t\r\n") + 1);
            action.erase(action.find_last_not_of(" \t\r\n") + 1);
            specStr.erase(specStr.find_last_not_of(" \t\r\n") + 1);
            
            try {
                PolicyRule rule;
                rule.resource = resource;
                rule.user = user;
                rule.action = action;
                rule.specificity = std::stoi(specStr);
                m_rules.push_back(rule);
            } catch (const std::exception& e) {
                // Skip malformed lines
                continue;
            }
        }
    }
    
    file.close();
    return !m_rules.empty();
}

PolicyEngine::Decision PolicyEngine::evaluate(const std::string& user, const std::string& resource) {
    // Find matching rules for this user+resource
    // Rules can match on:
    //   - Exact resource name (e.g., "customers", "orders")
    //   - Wildcard "*" (applies to all resources)
    std::vector<PolicyRule> matching;
    
    for (const auto& rule : m_rules) {
        // Match user
        if (rule.user != user) continue;
        
        // Match resource (exact match or wildcard "*")
        if (rule.resource != "*" && rule.resource != resource) continue;
        
        matching.push_back(rule);
    }
    
    // No matching rules → default DENY (secure by default)
    if (matching.empty()) {
        return {"DENY", "No matching policy rule (default deny)"};
    }
    
    // Sort by specificity (higher = more specific, takes precedence)
    // More specific rules override general ones (e.g., "customers" BLOCK beats "*" ALLOW)
    std::sort(matching.begin(), matching.end(),
        [](const PolicyRule& a, const PolicyRule& b) {
            return a.specificity > b.specificity;
        });
    
    // Get highest specificity value
    int maxSpec = matching[0].specificity;
    
    // Check if any highest-specificity rule is BLOCK
    // If any BLOCK rule has the highest specificity, deny access
    for (const auto& rule : matching) {
        if (rule.specificity == maxSpec && rule.action == "BLOCK") {
            return {"DENY", "Blocked by policy rule: " + rule.resource};
        }
    }
    
    // If all highest-specificity rules are ALLOW, grant access
    return {"ALLOW", "Matched policy rule with specificity " + std::to_string(maxSpec)};
}
