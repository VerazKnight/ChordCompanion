-- chords.sql
--
-- Schema and built-in rows for chords.db, the chord type database.
-- This file is embedded into the app at build time and applied every time
-- chords.db is opened:
--   * the table is created if it does not exist yet;
--   * every built-in row is inserted, or updated to match this file.
-- Rows added to chords.db by hand (with a suffix not listed here) are kept.
--
-- Columns
--   suffix         Text after the root in a chord symbol: '' = C, 'm' = Cm.
--                  Unique; it is also how quiz history refers to a chord type.
--   name           Full name shown to the player: "Major", "Dominant 7th".
--   intervals      Semitones above the root, separated by spaces, starting
--                  with 0 (the root). Major is '0 4 7'.
--   priority       Lower wins when two chord types contain the same notes.
--   display_order  Order in menus and legends.
--
-- Adding a chord type is one row, for example:
--   ('7',    'Dominant 7th',        '0 4 7 10', 10, 10),
--   ('maj7', 'Major 7th',           '0 4 7 11', 11, 11),
--   ('m7',   'Minor 7th',           '0 3 7 10', 12, 12),
--   ('m7b5', 'Half-diminished 7th', '0 3 6 10', 13, 13),
--   ('dim7', 'Diminished 7th',      '0 3 6 9',  14, 14),

CREATE TABLE IF NOT EXISTS chord_types (
    id            INTEGER PRIMARY KEY,
    suffix        TEXT    NOT NULL UNIQUE,
    name          TEXT    NOT NULL,
    intervals     TEXT    NOT NULL,
    priority      INTEGER NOT NULL DEFAULT 0,
    display_order INTEGER NOT NULL DEFAULT 0
);

INSERT INTO chord_types (suffix, name, intervals, priority, display_order) VALUES
    ('',    'Major',      '0 4 7', 0, 0),
    ('m',   'Minor',      '0 3 7', 1, 1),
    ('dim', 'Diminished', '0 3 6', 2, 2),
    ('aug', 'Augmented',  '0 4 8', 3, 3)
ON CONFLICT (suffix) DO UPDATE SET
    name          = excluded.name,
    intervals     = excluded.intervals,
    priority      = excluded.priority,
    display_order = excluded.display_order;
