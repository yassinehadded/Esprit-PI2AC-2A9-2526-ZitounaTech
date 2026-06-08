-- =============================================================================
-- Heures supplémentaires (MySQL 8+) — même logique fonctionnelle qu’Oracle
-- TOTAL_PAYMENT calculé par colonne GENERATED ou trigger selon version.
-- =============================================================================

CREATE TABLE IF NOT EXISTS HR_OVERTIME (
    ID_OVERTIME   BIGINT NOT NULL AUTO_INCREMENT,
    ID_EMPLOYEE   INT NOT NULL,
    WORK_DATE     DATE NOT NULL,
    EXTRA_HOURS   DECIMAL(6, 2) NOT NULL,
    HOURLY_BONUS  DECIMAL(10, 2) NOT NULL DEFAULT 15.00,
    TOTAL_PAYMENT DECIMAL(14, 2) GENERATED ALWAYS AS (ROUND(EXTRA_HOURS * HOURLY_BONUS, 2)) STORED,
    NOTES         VARCHAR(500) NULL,
    CREATED_AT    DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (ID_OVERTIME),
    CONSTRAINT FK_HR_OT_EMP FOREIGN KEY (ID_EMPLOYEE)
        REFERENCES EMPLOYEE (ID) ON DELETE CASCADE,
    CONSTRAINT CHK_HR_OT_HOURS CHECK (EXTRA_HOURS > 0 AND EXTRA_HOURS <= 48),
    CONSTRAINT CHK_HR_OT_RATE CHECK (HOURLY_BONUS >= 0),
    UNIQUE KEY UQ_HR_OT_EMP_DAY (ID_EMPLOYEE, WORK_DATE),
    KEY IDX_HR_OT_WORK_DATE (WORK_DATE),
    KEY IDX_HR_OT_EMP (ID_EMPLOYEE)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Si votre MySQL ne supporte pas GENERATED STORED pour DECIMAL dérivé,
-- supprimez TOTAL_PAYMENT du DDL ci-dessus et créez un trigger BEFORE INSERT/UPDATE
-- équivalent à celui d’Oracle.
