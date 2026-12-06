-- Table for player submissions (priority decks, issue reports, gap reports).
-- Servatrice creates it itself at startup with CREATE TABLE IF NOT EXISTS, so running this is optional.
-- Use it if the server's database account may not create tables. It does NOT change the schema version.
-- If your [database] prefix is not "cockatrice", replace the table name accordingly (<prefix>_submissions).
CREATE TABLE IF NOT EXISTS cockatrice_submissions (
  id VARCHAR(100) NOT NULL,
  kind VARCHAR(20) NOT NULL,                  -- priority_deck | issue_report | gap_report
  created BIGINT NOT NULL,                    -- seconds since the epoch (UTC)
  submitter VARCHAR(255) NOT NULL DEFAULT '',
  status VARCHAR(10) NOT NULL DEFAULT 'pending', -- pending | handled
  handled_by VARCHAR(255) NULL,
  handled_at BIGINT NULL,
  payload_json MEDIUMTEXT NOT NULL,
  PRIMARY KEY (id),
  KEY status_kind_created (status, kind, created)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
