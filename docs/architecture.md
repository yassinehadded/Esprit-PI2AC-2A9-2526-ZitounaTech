# Architecture — ZitounaTech

## 1. Overview

ZitounaTech is a **desktop ERP** for olive oil press management, built with **Qt 6.7** and **C++17**. It follows a **modular widget architecture** with a single **Oracle Database** as the source of truth, optional **IoT authentication** via Arduino, and **cloud AI** via Hugging Face.

> *L'intelligence au service de la presse d'olive.*

---

## 2. High-Level Architecture

```
┌──────────────┐     ┌─────────────────────────────┐     ┌──────────────────┐
│   Arduino    │────►│     ZitounaTech (Qt 6)        │────►│  Oracle Database │
│  PIN/Finger  │     │  Desktop · C++17 · Widgets    │     │  via QODBC       │
└──────────────┘     └──────────────┬──────────────┘     └──────────────────┘
                                    │
                                    ▼
                           ┌─────────────────┐
                           │  Hugging Face   │
                           │  Inference API  │
                           │  (optional)     │
                           └─────────────────┘
```

---

## 3. Architectural Layers

| Layer | Components | Responsibility |
|-------|------------|----------------|
| **Presentation** | `MainWindow`, `*Widget`, `mainwindow.ui` | User interface, navigation, charts, exports |
| **Business logic** | `*Engine`, `*Manager`, `*Calculator` | Scheduling, fraud scoring, stock prediction, loyalty |
| **AI services** | `*AiClient`, `*AiAnalyzer`, `LlmClient` | LLM requests, local scoring, prompt building |
| **Persistence** | `Connection`, `*Database`, QSqlQuery | Oracle ODBC access, DDL ensure, CRUD |
| **IoT** | `ArduinoHandler`, `*Dialog` | Serial communication, PIN/fingerprint auth |
| **Configuration** | `EnvLoader`, `.env` | Secrets and environment-driven settings |

---

## 4. Module Map

| Domain | Key files | Function |
|--------|-----------|----------|
| **HR & employees** | `mainwindow.cpp`, `employeemanager`, `payrollwidget`, `planningwidget` | Employees, leave, overtime, payroll, scheduling |
| **Finance** | `mainwindow_clientsfinance.cpp`, `financeintelligencewidget`, `facture` | Invoices, fraud, AI accountant, recommendations |
| **Clients & loyalty** | `client`, `FideliteWidget`, `FideliteCalculator` | CRM, loyalty scoring, AI comments |
| **Suppliers** | `fournisseur`, `supplierintelligencewidget` | Supplier CRM, invoice AI analysis |
| **Stock** | `stock`, `stockaiengine`, `stockanalyticsdashboard` | Inventory, predictions, alerts |
| **Equipment** | `equipement`, `suiviciternewidget`, `equipementaichat` | Machines, tanks, breakdown reports |
| **Recruitment** | `recruitmentwidget`, `CANDIDATE_CV` table | CV analysis, AI matching |
| **Security** | `fingerprintlogindialog`, `pindialog`, `arduinohandler` | Biometric & PIN access |

---

## 5. Startup Sequence

1. `main.cpp` — create `QApplication`
2. Verify **OpenSSL** (`QSslSocket::supportsSsl()`)
3. Load **`.env`** via `EnvLoader::loadDotEnvAuto()`
4. Open **Oracle ODBC** via `Connection::createConnect()`
5. Show `MainWindow`

---

## 6. Data Flow — Typical Operation

```
User action (UI widget)
    → Business engine / manager
        → QSqlQuery (Oracle)
            → UI refresh / charts / alerts
```

**AI-enriched flow:**

```
User question
    → Local analyzer (optional pre-score)
        → *AiClient (HTTPS → Hugging Face)
            → Response displayed + optional persist (AI tables)
```

---

## 7. Design Principles

| Principle | Implementation |
|-----------|----------------|
| **Single source of truth** | One Oracle database for all modules |
| **Modularity** | Separate widgets/engines per business domain |
| **Resilience** | Local AI scoring works without cloud API key |
| **Security** | Credentials in `.env`, never committed to Git |
| **Responsiveness** | `Qt Concurrent` for heavy operations off the UI thread |
| **Industry 4.0** | IoT auth + predictive analytics + centralized data |

---

## 8. Technology Stack

| Category | Technology |
|----------|------------|
| UI framework | Qt 6.7 Widgets, Charts, SVG, PrintSupport |
| Language | C++17 |
| Database | Oracle XE+ · QODBC |
| AI | Hugging Face Inference API |
| IoT | Arduino UNO · AS608 fingerprint · keypad |
| Build | qmake · MinGW 64-bit |

---

## 9. Deployment Model

- **Target:** Windows desktop (primary), Linux/macOS possible with Qt + Oracle ODBC
- **Distribution:** `ZITOUNA_TEch.exe` + Qt DLLs (`windeployqt`) + OpenSSL DLLs + local `.env`
- **No server component:** application connects directly to Oracle and external AI APIs

---

## 10. Related Documentation

- [Database schema](database/schema.md)
- [ERD diagram](database/erd.md)
- [Use cases](diagrams/use-case.md)
- [Class diagram](diagrams/class-diagram.md)
- [AI sequence diagram](diagrams/sequence-ai.md)
