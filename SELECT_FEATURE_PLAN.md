# SELECT Feature Plan

## Goal
Plan the implementation of the `SELECT` query functionality for the CSV mini database.

## Scope
- Support parsing `SELECT` queries with one or more column names.
- Support `SELECT *` to return all columns.
- Support `FROM` clause to specify the CSV source file.
- Support optional `WHERE` conditions with equality checks and `OR` logic.
- Validate requested column names against the CSV headers.
- Output selected columns and matching rows in tab-separated format.

## Implementation Steps
1. Parse the query string into `SELECT`, `FROM`, and optional `WHERE` components.
2. Parse the selected column list and handle `*` as a wildcard.
3. Load CSV headers and rows from the specified file.
4. Resolve column names to header indexes.
5. Evaluate `WHERE` conditions and filter rows accordingly.
6. Print the selected header row and matching data rows.

## Acceptance Criteria
- A valid query like `SELECT location,temp_max_c FROM weather_data.csv WHERE condition = 'Sunny'` returns only the requested columns.
- `SELECT * FROM weather_data.csv` returns every column.
- Unknown column names produce a clear error message.
- Invalid query syntax is handled gracefully.
