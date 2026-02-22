/*
 * PolicyEngine - Access Control
 * Evaluates policies with specificity-based precedence
 */
#pragma once

#include "types.h"
#include <string>
#include <vector>

/// Manages access control policy evaluation
class PolicyEngine {
public:
    /// Represents an access control decision
    struct Decision {
        std::string action;  // "ALLOW" or "DENY"
        std::string reason;  // Explanation of decision
    };
    
    /// Constructor - loads policies from file
    /// @param policiesFile path to policies.txt configuration file
    /// @throws std::runtime_error if file cannot be opened
    PolicyEngine(const std::string& policiesFile);
    
    /// Destructor - std library containers handle cleanup
    ~PolicyEngine() = default;
    
    /// Evaluate if user can access resource
    /// Uses specificity-based precedence: higher specificity wins
    /// BLOCK action always denies if it has highest specificity
    /// Default behavior: DENY (no matching rules = denied)
    /// @param user username to evaluate
    /// @param resource table or resource name to access
    /// @return Decision struct with action (ALLOW/DENY) and reason
    Decision evaluate(const std::string& user, const std::string& resource);
    
    /// Load policies from configuration file
    /// @return true if policies loaded successfully
    /// @throws std::runtime_error if file cannot be opened
    bool loadPolicies();
    
private:
    std::string m_policiesFile;        // Path to policies.txt
    std::vector<PolicyRule> m_rules;   // All loaded policy rules
};
