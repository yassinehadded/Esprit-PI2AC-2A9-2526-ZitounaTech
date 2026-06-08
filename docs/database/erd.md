# Entity-Relationship Diagram (ERD)

Visual representation of the ZitounaTech Oracle schema.  
GitHub renders Mermaid diagrams natively. Export to PNG for reports if required.

---

## Core Business ERD

```mermaid
erDiagram
    EMPLOYEE ||--o{ CONGE_REQUEST : submits
    EMPLOYEE ||--o{ PAYROLL_AI_ANALYSIS : has
    EMPLOYEE ||--o{ PAYROLL_REWARDS : receives
    EMPLOYEE ||--o{ PAYROLL_SANCTIONS : receives
    EMPLOYEE ||--o{ PAYROLL_BONUS_SUGGESTIONS : receives

    CLIENT ||--o{ FACTURE : owns
    FOURNISSEUR ||--o{ FACTURE : supplies

    STOCK ||--o{ STOCK_HISTORY : tracks
    STOCK ||--o{ STOCK_MOVEMENTS : moves
    STOCK ||--o{ STOCK_PREDICTIONS : predicts
    STOCK ||--o{ STOCK_ALERTS : alerts

    FACTURE ||--o{ FRAUD_ANALYSIS : analyzed
    FACTURE ||--o{ FRAUD_ALERT : triggers

    EMPLOYEE {
        NUMBER ID PK
        VARCHAR2 NOM
        VARCHAR2 EMAIL UK
        VARCHAR2 CODE
        NUMBER FINGER_SLOT_ID
    }

    CLIENT {
        NUMBER ID_CLIENT PK
        VARCHAR2 NOM
        VARCHAR2 PRENOM
        VARCHAR2 EMAIL UK
        VARCHAR2 CIN UK
    }

    FOURNISSEUR {
        NUMBER ID_FOURNISSEUR PK
        VARCHAR2 NOM
        VARCHAR2 EMAIL UK
    }

    FACTURE {
        NUMBER ID_FACTURE PK
        NUMBER ID_CLIENT FK
        NUMBER ID_FOURNISSEUR FK
        NUMBER PRIX_UNITAIRE
        NUMBER QUANTITE
    }

    STOCK {
        NUMBER ID_STOCK PK
        VARCHAR2 TYPE_PRODUIT
        NUMBER QUANTITE
    }

    EQUIPEMENT {
        NUMBER ID PK
        VARCHAR2 REFERENCE
        VARCHAR2 ETAT
    }

    CONGE_REQUEST {
        NUMBER ID_CONGE PK
        NUMBER EMPLOYEE_ID FK
        VARCHAR2 STATUS
    }

    CANDIDATE_CV {
        NUMBER ID_CV PK
        CLOB CV_TEXT
        NUMBER SCORE
    }
```

---

## AI Extension Tables

```mermaid
erDiagram
    FACTURE ||--o{ FRAUD_ANALYSIS : "risk score"
    FACTURE ||--o{ FRAUD_ALERT : "alert"

    EMPLOYEE ||--o{ PAYROLL_AI_ANALYSIS : "RH score"

    FRAUD_ANALYSIS {
        NUMBER ID_FRAUD_ANALYSIS PK
        NUMBER ID_FACTURE
        NUMBER RISK_SCORE
        VARCHAR2 RISK_LEVEL
    }

    FINANCIAL_RECOMMENDATION {
        NUMBER ID_RECOMMENDATION PK
        NUMBER FINANCIAL_SCORE
        CLOB AI_RESPONSE
    }

    AI_ANALYSIS_HISTORY {
        NUMBER ID_HISTORY PK
        VARCHAR2 ANALYSIS_TYPE
        NUMBER GLOBAL_SCORE
    }
```

---

## Export to PNG (optional)

For printed reports or jury submission:

1. Open this file on GitHub or use [Mermaid Live Editor](https://mermaid.live/)
2. Export as PNG
3. Save as `docs/database/erd.png`
