-- =============================================================================
-- Heures supplémentaires (Oracle) — Plateforme Suivi Opérationnel / RH
-- Exécuter sur le même schéma que EMPLOYEE (SQL Developer : F5).
-- TOTAL_PAYMENT = EXTRA_HOURS * NVL(HOURLY_BONUS, 15) via trigger.
-- =============================================================================

-- Séquence --------------------------------------------------------------------
CREATE SEQUENCE HR_OVERTIME_SEQ
    START WITH 1
    INCREMENT BY 1
    NOCACHE
    NOCYCLE;

-- Table -----------------------------------------------------------------------
CREATE TABLE HR_OVERTIME (
    ID_OVERTIME   NUMBER         NOT NULL,
    ID_EMPLOYEE   NUMBER         NOT NULL,
    WORK_DATE     DATE           NOT NULL,
    EXTRA_HOURS   NUMBER(6, 2)   NOT NULL,
    HOURLY_BONUS  NUMBER(10, 2) DEFAULT 15 NOT NULL,
    TOTAL_PAYMENT NUMBER(14, 2) NOT NULL,
    NOTES         VARCHAR2(500),
    CREATED_AT    DATE           DEFAULT SYSDATE NOT NULL,
    CONSTRAINT PK_HR_OVERTIME PRIMARY KEY (ID_OVERTIME),
    CONSTRAINT FK_HR_OT_EMP FOREIGN KEY (ID_EMPLOYEE)
        REFERENCES EMPLOYEE (ID) ON DELETE CASCADE,
    CONSTRAINT CHK_HR_OT_HOURS CHECK (EXTRA_HOURS > 0 AND EXTRA_HOURS <= 48),
    CONSTRAINT CHK_HR_OT_RATE CHECK (HOURLY_BONUS >= 0),
    CONSTRAINT CHK_HR_OT_PAY CHECK (TOTAL_PAYMENT >= 0)
);

-- Un seul enregistrement par employé et par jour calendaire (évite les doublons)
CREATE UNIQUE INDEX UQ_HR_OT_EMP_DAY ON HR_OVERTIME (ID_EMPLOYEE, TRUNC(WORK_DATE));

CREATE INDEX IDX_HR_OT_WORK_DATE ON HR_OVERTIME (WORK_DATE);
CREATE INDEX IDX_HR_OT_EMP ON HR_OVERTIME (ID_EMPLOYEE);

-- Calcul automatique du montant ------------------------------------------------
CREATE OR REPLACE TRIGGER HR_OVERTIME_BI_TRG
    BEFORE INSERT ON HR_OVERTIME
    FOR EACH ROW
BEGIN
    IF :NEW.ID_OVERTIME IS NULL THEN
        SELECT HR_OVERTIME_SEQ.NEXTVAL INTO :NEW.ID_OVERTIME FROM DUAL;
    END IF;
    IF :NEW.HOURLY_BONUS IS NULL THEN
        :NEW.HOURLY_BONUS := 15;
    END IF;
    :NEW.TOTAL_PAYMENT := ROUND(NVL(:NEW.EXTRA_HOURS, 0) * NVL(:NEW.HOURLY_BONUS, 15), 2);
END;
/

CREATE OR REPLACE TRIGGER HR_OVERTIME_BU_TRG
    BEFORE UPDATE ON HR_OVERTIME
    FOR EACH ROW
BEGIN
    IF :NEW.HOURLY_BONUS IS NULL THEN
        :NEW.HOURLY_BONUS := 15;
    END IF;
    :NEW.TOTAL_PAYMENT := ROUND(NVL(:NEW.EXTRA_HOURS, 0) * NVL(:NEW.HOURLY_BONUS, 15), 2);
END;
/

-- Vérification
-- SELECT COUNT(*) FROM USER_TABLES WHERE TABLE_NAME = 'HR_OVERTIME';
