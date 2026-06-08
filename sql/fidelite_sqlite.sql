-- =============================================================================
-- ZitounaTech — Module Fidélité client (SQLite UNIQUEMENT)
-- =============================================================================
-- ATTENTION : NE PAS executer ce fichier dans Oracle SQL Developer !
-- Pour Oracle, utilisez uniquement : sql/fidelite_oracle.sql
-- =============================================================================

CREATE TABLE IF NOT EXISTS clients (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    nom TEXT NOT NULL,
    prenom TEXT NOT NULL,
    telephone TEXT,
    email TEXT,
    adresse TEXT,
    date_inscription TEXT NOT NULL DEFAULT (date('now'))
);

CREATE TABLE IF NOT EXISTS commandes (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    client_id INTEGER NOT NULL,
    date_commande TEXT NOT NULL DEFAULT (date('now')),
    type_service TEXT,
    quantite_kg REAL NOT NULL DEFAULT 0,
    statut TEXT DEFAULT 'validée',
    FOREIGN KEY (client_id) REFERENCES clients(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_commandes_client ON commandes(client_id);
CREATE INDEX IF NOT EXISTS idx_commandes_date ON commandes(date_commande);

-- Requête utilisée par FideliteCalculator (SQLite)
SELECT
    c.id,
    c.nom,
    c.prenom,
    c.date_inscription,
    COUNT(cmd.id) AS total_commandes,
    COALESCE(SUM(cmd.quantite_kg), 0) AS total_kg,
    COALESCE(AVG(cmd.quantite_kg), 0) AS moyenne_kg,
    CAST(julianday('now') - julianday(c.date_inscription) AS INTEGER) AS jours_inscription,
    CAST(julianday('now') - julianday(MAX(cmd.date_commande)) AS INTEGER) AS jours_derniere_cmd,
    COUNT(CASE WHEN cmd.date_commande >= date('now', '-30 days') THEN 1 END) AS commandes_ce_mois,
    COUNT(CASE WHEN cmd.date_commande >= date('now', '-365 days') THEN 1 END) AS commandes_annee
FROM clients c
LEFT JOIN commandes cmd ON cmd.client_id = c.id
GROUP BY c.id
ORDER BY total_commandes DESC;

-- Données de démonstration
INSERT INTO clients (nom, prenom, telephone, email, date_inscription)
VALUES ('Trabelsi', 'Karim', '98111222', 'karim@demo.tn', date('now', '-400 days'));

INSERT INTO commandes (client_id, date_commande, type_service, quantite_kg, statut)
VALUES (1, date('now', '-10 days'), 'Pressage', 320, 'validée'),
       (1, date('now', '-55 days'), 'Pressage', 280, 'validée'),
       (1, date('now', '-120 days'), 'Pressage', 410, 'validée');
