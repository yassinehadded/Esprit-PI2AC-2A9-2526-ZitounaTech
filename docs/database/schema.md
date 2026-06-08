# Database Schema — ZitounaTech

**Engine:** Oracle Database (XE 21c or compatible)  
**Access:** QODBC from Qt application  
**Scripts location:** [`../../sql/`](../../sql/)

---

## 1. Script Execution Order

Execute in Oracle SQL Developer (F5) with the same user configured in `.env`:

| Order | Script | Purpose |
|-------|--------|---------|
| 1 | `sql/full_oracle_schema.sql` | Core business tables |
| 2 | `sql/stock_oracle.sql` | Stock module extensions |
| 3 | `sql/equipement_oracle.sql` | Equipment module |
| 4 | `sql/stock_ai_analytics_oracle.sql` | Stock AI analytics |
| 5 | `sql/finance_ai_oracle.sql` | Finance fraud & recommendations |
| 6 | `sql/payroll_ai_oracle.sql` | Payroll AI tables |
| 7 | `sql/fidelite_oracle.sql` | Customer loyalty views/procedures |
| 8 | `sql/hr_payroll_sanctions_oracle.sql` | HR sanctions & rewards |
| 9 | `sql/hr_overtime_oracle.sql` | Overtime tracking |
| 10 | `sql/facture_fournisseur_link_oracle.sql` | Supplier invoice links |

**Verification:**

```sql
SELECT table_name FROM user_tables ORDER BY table_name;
```

---

## 2. Core Tables (`full_oracle_schema.sql`)

### EMPLOYEE

| Column | Type | Description |
|--------|------|-------------|
| ID | NUMBER PK | Auto via `EMPLOYEE_SEQ` |
| NOM | VARCHAR2(100) | Last name |
| EMAIL | VARCHAR2(120) UNIQUE | Email |
| TELEPHONE | VARCHAR2(20) | Phone |
| DEPART | VARCHAR2(100) | Department |
| POSTE | VARCHAR2(100) | Job title |
| SALAIRE | NUMBER(12,2) | Salary |
| DATE_DEBUT | DATE | Start date |
| MOT_DE_PASSE | VARCHAR2(255) | Password hash |
| CODE | VARCHAR2(4) | PIN code |
| FINGER_SLOT_ID | NUMBER | Fingerprint sensor slot (-1 = none) |

### CLIENT

| Column | Type | Description |
|--------|------|-------------|
| ID_CLIENT | NUMBER PK | Client ID |
| NOM, PRENOM | VARCHAR2(100) | Name |
| EMAIL | VARCHAR2(120) UNIQUE | Email |
| TELEPHONE | VARCHAR2(20) UNIQUE | Phone |
| CIN | VARCHAR2(8) UNIQUE | National ID |
| GENRE | VARCHAR2(20) | Gender |
| DATE_ENREGISTREMENT | DATE | Registration date |
| ACHATS | VARCHAR2(100) | Purchase notes |

### FOURNISSEUR

| Column | Type | Description |
|--------|------|-------------|
| ID_FOURNISSEUR | NUMBER PK | Supplier ID |
| NOM | VARCHAR2(100) | Name |
| REGION | VARCHAR2(100) | Region |
| EMAIL | VARCHAR2(120) UNIQUE | Email |
| TYPE_FOURNISSEUR | VARCHAR2(80) | Supplier type |
| DATE_AJOUT | DATE | Added date |
| STATUS_FOURNISSEUR | VARCHAR2(40) | Status |
| TELEPHONE | VARCHAR2(20) | Phone |

### FACTURE

| Column | Type | Description |
|--------|------|-------------|
| ID_FACTURE | NUMBER PK | Invoice ID |
| MATRICULE_FISCAL | VARCHAR2(20) | Tax ID |
| NOM_ENTREPRISE | VARCHAR2(100) | Company name |
| TYPE_FACTURE | VARCHAR2(80) | Invoice type |
| DATE_FACTURATION | DATE | Invoice date |
| PRIX_UNITAIRE | NUMBER(14,2) | Unit price (> 0) |
| QUANTITE | NUMBER(10) | Quantity (> 0) |
| ID_CLIENT | NUMBER FK → CLIENT | Client reference |
| ID_FOURNISSEUR | NUMBER FK → FOURNISSEUR | Supplier reference |
| SIGNATURE_ELEC | VARCHAR2(64) | Electronic signature hash |

**Indexes:** `IDX_FACTURE_DATE`, `IDX_FACTURE_CLIENT`, `IDX_FACTURE_FOUR`

### STOCK

| Column | Type | Description |
|--------|------|-------------|
| ID_STOCK | NUMBER PK | Stock item ID |
| TYPE_PRODUIT | VARCHAR2(200) | Product type |
| REGION | VARCHAR2(200) | Storage region |
| QUANTITE | NUMBER(12,2) | Quantity |
| DATE_STOCK | DATE | Stock date |

### EQUIPEMENT

| Column | Type | Description |
|--------|------|-------------|
| ID | NUMBER PK | Equipment ID |
| REFERENCE, MODELE, MARQUE | VARCHAR2 | Equipment identifiers |
| TYPE_EQUI | VARCHAR2(200) | Equipment type |
| ETAT | VARCHAR2(50) | State |
| NUMERO_SERIE | VARCHAR2(100) | Serial number |
| COUT | NUMBER(12,2) | Cost |
| DATE_AJOUT | DATE | Added date |

### CONGE_REQUEST

| Column | Type | Description |
|--------|------|-------------|
| ID_CONGE | NUMBER PK | Leave request ID |
| EMPLOYEE_ID | NUMBER FK → EMPLOYEE | Employee |
| DATE_DEBUT, DATE_FIN | DATE | Leave period |
| STATUS | VARCHAR2(20) | PENDING / APPROVED / REJECTED |
| REASON | VARCHAR2(1000) | Reason |

### CANDIDATE_CV

| Column | Type | Description |
|--------|------|-------------|
| ID_CV | NUMBER PK | CV record ID |
| FILE_NAME, FILE_PATH | VARCHAR2 | CV file info |
| CV_TEXT | CLOB | Extracted text |
| JOB_REQUIREMENTS | CLOB | Target job description |
| SCORE | NUMBER(3) | AI match score 0–100 |
| RECOMMENDATION | VARCHAR2(30) | AI recommendation |
| EXTRACTED_SKILLS, MISSING_SKILLS | CLOB | Skill analysis |

---

## 3. Finance AI Tables (`finance_ai_oracle.sql`)

| Table | Purpose |
|-------|---------|
| FRAUD_ANALYSIS | Fraud risk scores and AI analysis per invoice |
| FRAUD_ALERT | Fraud alert messages |
| FINANCIAL_RECOMMENDATION | AI financial recommendations |
| AI_ANALYSIS_HISTORY | Global analysis history |

---

## 4. Payroll AI Tables (`payroll_ai_oracle.sql`)

| Table | Purpose |
|-------|---------|
| PAYROLL_AI_ANALYSIS | RH performance score per employee |
| PAYROLL_REWARDS | AI-suggested rewards |
| PAYROLL_SANCTIONS | AI-suggested sanctions |
| PAYROLL_BONUS_SUGGESTIONS | AI-suggested bonuses |

All reference `EMPLOYEE(ID)` with `ON DELETE CASCADE`.

---

## 5. Stock AI Tables (`stock_ai_analytics_oracle.sql`)

| Table | Purpose |
|-------|---------|
| STOCK_HISTORY | Historical stock levels |
| STOCK_MOVEMENTS | Detailed movements (ENTREE/SORTIE/AJUSTEMENT) |
| STOCK_PREDICTIONS | AI prediction results |
| STOCK_ANALYTICS | Daily KPIs |
| STOCK_ALERTS | Intelligent alerts (rupture, anomaly) |

---

## 6. Entity Relationships (Summary)

```
EMPLOYEE ──< CONGE_REQUEST
EMPLOYEE ──< PAYROLL_AI_* tables
CLIENT   ──< FACTURE
FOURNISSEUR ──< FACTURE
STOCK    ──< STOCK_HISTORY / STOCK_MOVEMENTS / predictions
FACTURE  ──< FRAUD_ANALYSIS / FRAUD_ALERT
```

See [erd.md](erd.md) for the visual diagram.

---

## 7. Connection Configuration

Set in `.env` (copy from `.env.example`):

```env
ZITOUNATECH_DB_USER=your_oracle_user
ZITOUNATECH_DB_PASSWORD=your_oracle_password
ZITOUNATECH_DB_DSN=zitounatech
```

Application class: `Connection` (`connection.cpp`).
