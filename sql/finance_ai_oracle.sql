-- =============================================================================
-- ZitounaTech — Tables IA financiere (Oracle)
-- Detection fraude + recommandations + historique
-- =============================================================================

CREATE TABLE FRAUD_ANALYSIS (
    ID_FRAUD_ANALYSIS   NUMBER PRIMARY KEY,
    ID_FACTURE          NUMBER,
    RISK_SCORE          NUMBER(3),
    ANOMALY_TYPE        VARCHAR2(255),
    AI_ANALYSIS         CLOB,
    RISK_LEVEL          VARCHAR2(50),
    DETECTED_AT         TIMESTAMP DEFAULT SYSTIMESTAMP
);

CREATE TABLE FRAUD_ALERT (
    ID_FRAUD_ALERT      NUMBER PRIMARY KEY,
    ID_FACTURE          NUMBER,
    ALERT_MESSAGE       VARCHAR2(1000),
    ALERT_LEVEL         VARCHAR2(50),
    CREATED_AT          TIMESTAMP DEFAULT SYSTIMESTAMP
);

CREATE TABLE FINANCIAL_RECOMMENDATION (
    ID_RECOMMENDATION       NUMBER PRIMARY KEY,
    RECOMMENDATION_TEXT     CLOB,
    FINANCIAL_SCORE         NUMBER(3),
    RECOMMENDATION_TYPE     VARCHAR2(100),
    AI_RESPONSE             CLOB,
    GENERATED_AT            TIMESTAMP DEFAULT SYSTIMESTAMP
);

CREATE TABLE AI_ANALYSIS_HISTORY (
    ID_HISTORY          NUMBER PRIMARY KEY,
    ANALYSIS_TYPE       VARCHAR2(100),
    GLOBAL_SCORE        NUMBER(3),
    SUMMARY_TEXT        CLOB,
    CREATED_AT          TIMESTAMP DEFAULT SYSTIMESTAMP
);

COMMIT;
