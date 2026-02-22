# SQL Proxy Service

## What This Is

A small SQL proxy that sits between users and MySQL. It:
- Validates who's asking (user authentication)
- Checks if they're allowed to access the tables they're requesting (policy enforcement)
- Executes allowed queries, blocks denied ones
- Logs everything for audit trails
- Identifies sensitive data (email, phone) in results and warns about it

## Quick Start

```bash
cd sql-proxy-service
docker build -f docker/Dockerfile.proxy -t sql-proxy:latest .
docker-compose up -d
```

Wait ~10 seconds for MySQL to initialize, then test:
```bash
docker-compose exec proxy sql-proxy admin "SELECT * FROM customers"
```

## How It Works

**Interaction Model:** Service-based CLI interface

Invoking the proxy with a username and SQL statement:
```bash
docker-compose exec proxy sql-proxy <username> "<SQL statement>"
```

The proxy then:
1. Validates the user exists and is active
2. Parses the SQL to identify tables and statement type
3. Checks access policies (does this user have permission?)
4. If allowed: executes the query against MySQL
5. If denied: returns an error without executing
6. Logs the entire attempt (success or failure) for auditing
7. If successful: identifies any PII columns (email, phone) and warns about them

**Why CLI instead of transparent proxy?** Simpler to demonstrate and audit. In production, you'd intercept all MySQL connections (transparent proxy), but for this exercise, explicit invocation is clearer.

## Configuration

### Users (`config/users.txt`)
```
username,active
admin,1
john,1
jane,1
guest,0
```
`active=1` means the user can log in; `active=0` blocks all access.

### Policies (`config/policies.txt`)
```
resource,user,action,specificity
*,admin,ALLOW,100
customers,john,ALLOW,50
orders,john,BLOCK,100
customers,jane,ALLOW,50
orders,jane,BLOCK,100
```
Rules are evaluated by specificity (highest wins). If the highest-specificity rule is BLOCK, access is denied. If no rules match, default deny.

## Building & Running

### Docker (Recommended)

**Start the service:**
```bash
docker build -f docker/Dockerfile.proxy -t sql-proxy:latest .
docker-compose up -d
```

**Verify containers are running:**
```bash
docker-compose ps
```

**Stop the service:**
```bash
docker-compose down       # Keeps data
docker-compose down -v    # Removes everything including volumes
```

### Local Build (Linux/macOS with MySQL Connector/C++ installed)

> **Note:** This build method has not been tested by the author. The verified setup uses Docker.

**Install dependencies & build:**
```bash
sudo apt-get install libmysqlcppconn-dev cmake g++
cmake .
make
```

**Run (requires MySQL running on localhost:3306):**
```bash
./sql-proxy admin "SELECT * FROM customers"
```

## Testing: All 12 Scenarios

Run these commands in order:

### Test 1: Admin SELECT (allowed, with PII)
```bash
docker-compose exec proxy sql-proxy admin "SELECT * FROM customers"
```
**Expected:** SUCCESS
```
=== SQL Proxy Service ===
User: admin
Statement Type: SELECT
Status: SUCCESS

=== Query Results ===
Rows returned: 3
id | name            | email              | phone
1  | Alice Smith     | alice@example.com  | 555-0001
2  | Bob Johnson     | bob@example.com    | 555-0002
3  | Charlie Brown   | charlie@example.com| 555-0003

=== PII Classifications ===
  - Column 'email': PII.Email
  - Column 'phone': PII.Phone
```

### Test 2: John SELECT customers (allowed, table-specific rule)
```bash
docker-compose exec proxy sql-proxy john "SELECT * FROM customers"
```
**Expected:** SUCCESS (john has `customers,john,ALLOW,50`)
```
=== Query Results ===
Rows returned: 3
...
```

### Test 3: John SELECT orders (denied, blocked by specificity)
```bash
docker-compose exec proxy sql-proxy john "SELECT * FROM orders"
```
**Expected:** DENY
```
ERROR: Access denied - Policy evaluation: Blocked by policy rule: orders (table: ORDERS)
```

### Test 4: Inactive user (guest)
```bash
docker-compose exec proxy sql-proxy guest "SELECT * FROM customers"
```
**Expected:** DENY
```
ERROR: User validation failed: User is inactive: guest
```

### Test 5: Unknown user
```bash
docker-compose exec proxy sql-proxy nonexistent "SELECT * FROM customers"
```
**Expected:** DENY
```
ERROR: User validation failed: User not found: nonexistent
```

### Test 6: Admin INSERT (write operation, allowed)
```bash
docker-compose exec proxy sql-proxy admin "INSERT INTO customers (name, email, phone) VALUES ('Test User', 'test@example.com', '555-9999')"
```
**Expected:** SUCCESS
```
=== SQL Proxy Service ===
User: admin
Statement Type: INSERT
Status: SUCCESS
```

### Test 7: Admin UPDATE (write operation, allowed)
```bash
docker-compose exec proxy sql-proxy admin "UPDATE customers SET email = 'newemail@example.com' WHERE id = 1"
```
**Expected:** SUCCESS
```
=== SQL Proxy Service ===
User: admin
Statement Type: UPDATE
Status: SUCCESS
Rows affected: 1
```

### Test 8: Admin DELETE (write operation, allowed)
```bash
docker-compose exec proxy sql-proxy admin "DELETE FROM customers WHERE id = 4"
```
**Expected:** SUCCESS
```
=== SQL Proxy Service ===
User: admin
Statement Type: DELETE
Status: SUCCESS
Rows affected: 1
```

### Test 9: Admin CREATE TABLE (DDL, allowed)
```bash
docker-compose exec proxy sql-proxy admin "CREATE TABLE test_table (id INT PRIMARY KEY, name VARCHAR(100))"
```
**Expected:** SUCCESS
```
=== SQL Proxy Service ===
User: admin
Statement Type: CREATE
Status: SUCCESS
```

### Test 10: Admin DROP TABLE (DDL, allowed)
```bash
docker-compose exec proxy sql-proxy admin "DROP TABLE test_table"
```
**Expected:** SUCCESS
```
=== SQL Proxy Service ===
User: admin
Statement Type: DROP
Status: SUCCESS
```

### Test 11: Jane SELECT customers (allowed, different policy)
```bash
docker-compose exec proxy sql-proxy jane "SELECT id, name FROM customers"
```
**Expected:** SUCCESS (jane has `customers,jane,ALLOW,50`)

### Test 12: Jane SELECT orders (denied)
```bash
docker-compose exec proxy sql-proxy jane "SELECT * FROM orders"
```
**Expected:** DENY (jane has `orders,jane,BLOCK,100`)

## Audit Log Format

Every query (allowed or denied) gets logged to `logs/audit.log`:
```
2026-02-21 19:43:52 | USER=admin | DECISION=ALLOW | REASON=Query executed successfully | SQL=SELECT * FROM customers | CLASSIFICATIONS=email:PII.Email,phone:PII.Phone
2026-02-21 19:55:28 | USER=john | DECISION=DENY | REASON=Policy evaluation: Blocked by policy rule: orders (table: ORDERS) | SQL=SELECT * FROM orders | CLASSIFICATIONS=
```

## Design Decisions

### 1. Execute DDL/DML if policies allow, not just log

**Decision:** Actually execute INSERT, UPDATE, DELETE, CREATE, DROP if the user has permission. Provides complete proxy functionality instead of just logging.

**Alternative:** Passive mode (log without executing). Rejected—doesn't enforce access control.

### 2. CLI interface, not transparent proxy

**Decision:** Explicit invocation (`sql-proxy <username> "<SQL>"`) rather than automatic interception. Simpler to implement and audit; apps know they're using a proxy.

**Trade-off:** Requires app modification (not transparent). Production would add automatic interception at the network level.

### 3. Specificity-based policy precedence with secure defaults

**Decision:** Higher specificity number wins. If no rules match, default DENY. Allows different access thresholds per user while remaining secure by default.

Example: `*,admin,ALLOW,100` (general) overridden by `orders,admin,BLOCK,200` (specific).

### 4. Column Extraction using regex (best-effort SQL parsing)

**Decision:** Regex-based SQL analysis instead of a full parser. Fast and maintainable for MVP; handles ~95% of typical SQL.

**Trade-off:** Won't handle subqueries, CTEs, aliases, or complex JOINs. Sufficient for policy enforcement at table level.

### 5. Case-insensitive SQL parsing with lowercase config

**Decision:** Normalize all SQL to uppercase for analysis, then lowercase for policy matching. Prevents case-sensitivity bugs in policy matching.

**Trade-off:** Incompatible with case-sensitive MySQL tables (rare setup).

### 6. Multi-table access with ANY-denies-all semantics

**Decision:** For multi-table queries, user must have access to ALL tables or query is denied. Conservative security against JOIN-based data leakage.

**Trade-off:** More restrictive. Row-level filtering would be more granular.

### 7. Single-threaded, single-connection architecture

**Decision:** Each request opens and closes its own MySQL connection. No connection pooling or async handling. Simpler for MVP; self-contained request handling.

**Trade-off:** Performance—typical throughput ~100 req/sec due to connection overhead. Production upgrades: pooling (3-5x improvement), prepared statements, async handling.

## Limitations & Assumptions

### Limitations

**SQL Parsing:**
- Regex-based, not a full parser. Handles typical SQL (SELECT, INSERT, UPDATE, DELETE, CREATE/ALTER/DROP) but won't support subqueries, CTEs, complex JOINs, or table aliasing.

**Access Control:**
- Table-level only (no row-level or column-level filtering).

**Architecture:**
- Single-threaded, one connection per request. Target throughput: ~100 req/sec (demo scale, not production).
- No connection pooling, prepared statements, or async handling.

**Credentials:**
- Stored in environment variables. Fine for demo; production would use Vault or K8s secrets.

### Assumptions

**Configuration:**
- Table names in policies are lowercase; SQL is case-insensitive
- Database initialized with schema.sql and seed_data.sql before startup
- `users.txt` and `policies.txt` exist in `/etc/sql-proxy/` (Docker) or `./config/` (local)

**Environment:**
- MySQL 8.0 compatible
- Database accessible on configured host:port
- Users have read permissions on all policy-relevant tables

**Deployment:**
- One proxy instance per container
- No multi-instance coordination needed
- No authentication on the proxy itself (assumes secure network)

## What Gets Logged

### Successful Query
```
2026-02-21 19:43:52 | USER=admin | DECISION=ALLOW | REASON=Query executed successfully | SQL=SELECT * FROM customers | CLASSIFICATIONS=email:PII.Email,phone:PII.Phone
```

### Denied by Policy
```
2026-02-21 19:55:28 | USER=john | DECISION=DENY | REASON=Policy evaluation: Blocked by policy rule: orders (table: ORDERS) | SQL=SELECT * FROM orders | CLASSIFICATIONS=
```

### User Validation Failure
```
2026-02-21 20:01:15 | USER=baduser | DECISION=DENY | REASON=User validation failed: User not found: baduser | SQL=SELECT * FROM customers | CLASSIFICATIONS=
```

### Parse Error
```
2026-02-21 20:05:42 | USER=admin | DECISION=DENY | REASON=SQL parsing failed: Could not extract table names | SQL=INVALID SQL | CLASSIFICATIONS=
```

## Project Structure

```
src/
  ├── main.cpp              # Orchestrator (294 lines): 10-step pipeline
  ├── UserManager.*         # User authentication (users.txt validation)
  ├── SQLParser.*           # SQL parsing & table/column extraction (regex-based)
  ├── PolicyEngine.*        # Access control rules (policies.txt evaluation)
  ├── DatabaseConnector.*   # MySQL execution (MySQL Connector/C++)
  ├── Classifier.*          # PII detection (column name patterns)
  ├── AuditLogger.*         # Audit trail (logs/audit.log)
  └── types.h               # Shared data structures

config/
  ├── users.txt             # User definitions (username,active)
  └── policies.txt          # Access rules (resource,user,action,specificity)

sql/
  ├── schema.sql            # Database schema (3 tables: customers, orders, products)
  └── seed_data.sql         # Test data (9 rows across tables)

docker/
  ├── Dockerfile.proxy      # Multi-stage build (final image ~150MB)
  └── entrypoint.sh         # Container startup script

logs/                        # Audit logs (Docker volume)
```