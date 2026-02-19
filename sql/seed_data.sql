USE sqlproxy;

-- Insert sample customers (includes PII: email, phone)
INSERT INTO customers (name, email, phone) VALUES
('Alice Smith', 'alice@example.com', '555-0001'),
('Bob Johnson', 'bob@example.com', '555-0002'),
('Charlie Brown', 'charlie@example.com', '555-0003');

-- Insert sample orders
INSERT INTO orders (customer_id, amount) VALUES
(1, 99.99),
(1, 149.50),
(2, 75.00),
(3, 299.99);

-- Insert sample products
INSERT INTO products (name, price, description) VALUES
('Widget A', 19.99, 'Basic widget'),
('Widget B', 29.99, 'Advanced widget'),
('Gadget X', 49.99, 'Popular gadget');
