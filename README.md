<div align="center">

# 🫒 ZitounaTech

### *L'intelligence au service de la presse d'olive.*

**Plateforme de gestion intelligente pour presses d'olive**  
*Desktop · Oracle · Intelligence Artificielle · IoT · Industrie 4.0*

<br/>

[![Qt](https://img.shields.io/badge/Qt-6.7.3-41CD52?style=for-the-badge&logo=qt&logoColor=white)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![Oracle](https://img.shields.io/badge/Oracle-Database-F80000?style=for-the-badge&logo=oracle&logoColor=white)](https://www.oracle.com/database/)
[![AI](https://img.shields.io/badge/AI-Hugging%20Face-7C3AED?style=for-the-badge)](https://huggingface.co/)
[![IoT](https://img.shields.io/badge/IoT-Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![ESPRIT](https://img.shields.io/badge/ESPRIT-2025--2026-0EA5E9?style=for-the-badge)](https://www.esprit.tn/)

**Projet d'intégration finale · ESPRIT — École Supérieure Privée d'Ingénierie et de Technologies**

[Quick Start](#-quick-start) · [Installation](#-installation) · [Configuration](#-configuration) · [Architecture](#-architecture) · [Troubleshooting](#-troubleshooting)

</div>

---

## Table of Contents

- [Overview](#overview)
- [Key Features](#key-features)
- [Demo](#demo)
- [Screenshots](#screenshots)
- [Tech Stack](#tech-stack)
- [Architecture](#architecture)
- [Prerequisites](#prerequisites)
- [Quick Start](#-quick-start)
- [Installation](#-installation)
- [Database Setup](#-database-setup)
- [Configuration](#-configuration)
- [Build & Run](#-build--run)
- [Project Structure](#-project-structure)
- [Arduino IoT Setup (Optional)](#-arduino-iot-setup-optional)
- [Testing](#testing)
- [Deployment](#deployment)
- [Troubleshooting](#-troubleshooting)
- [Repository Branches](#repository-branches)
- [Contributors](#contributors)
- [License](#license)
- [Additional Resources](#additional-resources)
- [Project Documentation (`docs/`)](#project-documentation-docs)

---

## Overview

**ZitounaTech** is an all-in-one **desktop ERP** designed for olive oil presses, cooperatives, and agri-food SMEs. It unifies production, logistics, finance, human resources, and customer relations in a single **Qt 6** application backed by **Oracle Database**, enriched with **Artificial Intelligence** and optional **IoT** authentication.

| Dimension | Value proposition |
|-----------|-------------------|
| **Operational** | Real-time supervision, proactive alerts, full traceability |
| **Cognitive** | Predictive analytics, LLM assistants, anomaly detection |
| **Economic** | Cost optimization, automated reporting, financial intelligence |
| **Secure** | Biometric & PIN access control, role-based operations, audit trail |

> **Industry 4.0 vision:** Transform traditional olive presses into connected, data-driven production units — from harvest to yield.

---

## Key Features

| Module | Highlights |
|--------|------------|
| **Production & equipment** | Live machine monitoring, tank tracking, breakdown reports, equipment AI chat |
| **Inventory** | Stock management, AI rupture prediction, Qt Charts analytics dashboard |
| **Finance** | Invoicing, fraud scoring, AI advisor, virtual accountant (TVA, CNSS, forecasts) |
| **Suppliers** | Supplier CRM, invoice analysis, natural-language SQL assistant |
| **HR & payroll** | Scheduling, leave, overtime, payroll, AI fatigue/risk scoring, sanctions & rewards |
| **Clients & loyalty** | Client registry, loyalty scoring, AI-generated profile insights |
| **Security (IoT)** | Arduino PIN keypad + AS608 fingerprint sensor *(optional)* |
| **Reporting** | PDF / Excel export, QR invoice hosting *(optional Netlify)* |

---

## Demo

Demo assets live in [`demo/`](demo/). See [`demo/README.md`](demo/README.md) for full instructions.

| Asset | Path | Status |
|-------|------|--------|
| Demo video link | [`demo/demo-link.txt`](demo/demo-link.txt) | 🔲 Replace placeholder YouTube/Drive URL |
| Local demo video | `demo/zitounatech-demo.mp4` | 🔲 Optional — record 2–3 min walkthrough |
| Demo GIF | `demo/zitounatech-demo.gif` | 🔲 Optional — short animated preview |

**Suggested demo flow:** login → dashboard → stock AI alert → Finance Intelligence → HR payroll AI → PDF export.

---

## Screenshots

Add captures to [`demo/screenshots/`](demo/screenshots/). See [`demo/screenshots/README.md`](demo/screenshots/README.md) for the required list.

| Screen | File | Status |
|--------|------|--------|
| Main dashboard | `demo/screenshots/dashboard.png` | 🔲 To capture |
| Finance Intelligence | `demo/screenshots/finance-ai.png` | 🔲 To capture |
| Stock analytics | `demo/screenshots/stock-ai.png` | 🔲 To capture |
| HR & payroll AI | `demo/screenshots/payroll-ai.png` | 🔲 To capture |
| Equipment monitoring | `demo/screenshots/equipment.png` | 🔲 To capture |

```markdown
<!-- Uncomment once screenshots are added:
![Dashboard](demo/screenshots/dashboard.png)
-->
```

---

## Tech Stack

| Layer | Technologies |
|-------|-------------|
| **UI** | Qt 6.7 · Widgets · Charts · SVG · PrintSupport |
| **Application** | C++17 · Qt Concurrent · modular architecture |
| **Database** | Oracle Database · QODBC |
| **AI** | Hugging Face Inference API · optional Groq / Anthropic |
| **IoT** | Arduino · Qt SerialPort · AS608 fingerprint · keypad |
| **Build** | qmake · MinGW 64-bit (Windows) |
| **Embedded libs** | `qrcodegen` (QR codes) |

**Not required:** Node.js, Python, Docker, npm, or pip.

---

## Architecture

```
┌──────────────┐     ┌─────────────────────┐     ┌──────────────────┐
│   Arduino    │────►│  ZitounaTech (Qt)   │────►│  Oracle (ODBC)   │
│  PIN/Finger  │     │  C++17 Desktop App  │     │  Single source   │
└──────────────┘     └──────────┬──────────┘     └──────────────────┘
                                │
                                ▼
                       ┌─────────────────┐
                       │  Hugging Face   │
                       │  (optional AI)  │
                       └─────────────────┘
```

**Design principles**

- **Modular widgets** per business domain (HR, finance, stock, equipment)
- **Singleton database connection** via `Connection` class
- **Async workers** (`Qt Concurrent`) to keep the UI responsive
- **Graceful AI degradation** — local scoring works without cloud API
- **Environment-driven config** — secrets loaded from `.env`, never hardcoded in docs

---

## Prerequisites

Install these **before cloning**. Versions match the current project configuration.

| Component | Version | Required |
|-----------|---------|----------|
| **OS** | Windows 10/11 *(primary)*, Linux, or macOS | Yes |
| **Qt** | **6.7.3** with MinGW 64-bit | Yes |
| **Qt modules** | Widgets, Sql, Charts, Network, SerialPort, Svg, PrintSupport, Concurrent | Yes |
| **Compiler** | MinGW 11.2+ 64-bit *(bundled with Qt)* | Yes |
| **C++** | **C++17** | Yes |
| **Oracle Database** | Oracle XE 21c or compatible | Yes |
| **Oracle ODBC driver** | *Oracle in XE* (64-bit) | Yes |
| **SQL client** | Oracle SQL Developer | Recommended |
| **OpenSSL** | `libssl-3-x64.dll`, `libcrypto-3-x64.dll` *(from Qt bin)* | Yes |
| **Hugging Face account** | Free tier | Optional *(AI cloud features)* |
| **Arduino IDE** | 2.x | Optional *(IoT auth)* |

---

## 🚀 Quick Start

Follow these steps **in order**. A complete beginner should reach a running app in **under 10 minutes** *(excluding Oracle/Qt install time)*.

### Step 1 — Clone the repository

```powershell
git clone https://github.com/yassine5-kh/projet-qt.git
cd projet-qt
git checkout integration
```

> Use branch **`integration`** for the full merged application.

### Step 2 — Configure environment variables

```powershell
copy .env.example .env
notepad .env
```

Minimum `.env`:

```env
ZITOUNATECH_DB_USER=your_oracle_user
ZITOUNATECH_DB_PASSWORD=your_oracle_password
ZITOUNATECH_DB_DSN=zitounatech
```

Optional (enables cloud AI):

```env
HUGGINGFACE_API_KEY=hf_your_token_here
```

### Step 3 — Configure Oracle ODBC (64-bit)

1. Press `Win + R` → type `odbcad32.exe` in `C:\Windows\System32\` *(64-bit)*.
2. Go to **System DSN** → **Add**.
3. Select **Oracle in XE** *(or your Oracle ODBC driver)*.
4. Set **Data Source Name:** `zitounatech` *(must match `ZITOUNATECH_DB_DSN`)*.
5. Set **TNS Service Name:** `localhost:1521/XE` *(adjust to your instance)*.
6. Click **Test Connection** with your Oracle user/password.

### Step 4 — Initialize the database

Open **Oracle SQL Developer**, connect as your Oracle user, then execute *(F5)*:

```text
sql/full_oracle_schema.sql
```

Run additional scripts for AI modules if needed — see [Database Setup](#-database-setup).

### Step 5 — Build and launch

**Qt Creator *(recommended)*:**

1. Open `ZITOUNA_TEch.pro`.
2. Select kit **Desktop Qt 6.7.3 MinGW 64-bit**.
3. Press **Run** *(Ctrl+R)*.

**Command line:**

```powershell
$env:Path = "C:\Qt\6.7.3\mingw_64\bin;C:\Qt\Tools\mingw1120_64\bin;" + $env:Path
qmake ZITOUNA_TEch.pro
mingw32-make release
copy C:\Qt\6.7.3\mingw_64\bin\libssl-3-x64.dll release\
copy C:\Qt\6.7.3\mingw_64\bin\libcrypto-3-x64.dll release\
copy .env release\
release\ZITOUNA_TEch.exe
```

✅ **Success:** The main window opens with no SSL or ODBC error dialog.

---

## 📦 Installation

Detailed setup for tools not covered in Quick Start.

### Install Qt 6.7.3

1. Download the [Qt Online Installer](https://www.qt.io/download-qt-installer).
2. Install **Qt 6.7.3** → **MinGW 64-bit**.
3. Enable components: **Qt Charts**, **Qt SerialPort**, **Qt SVG**, **Qt Network**, **Qt SQL**.
4. Note the install path: `C:\Qt\6.7.3\mingw_64`.

### Install Oracle Database XE

1. Download [Oracle Database XE](https://www.oracle.com/database/technologies/appdev/xe.html).
2. Install and confirm service name *(default: `XE`, port `1521`)*.
3. Create an application user in SQL Developer or SQL\*Plus:

```sql
CREATE USER your_oracle_user IDENTIFIED BY your_oracle_password;
GRANT CONNECT, RESOURCE, CREATE VIEW, CREATE SEQUENCE TO your_oracle_user;
ALTER USER your_oracle_user QUOTA UNLIMITED ON USERS;
```

4. Install the **Oracle ODBC driver** and create the 64-bit System DSN — see [Quick Start Step 3](#step-3--configure-oracle-odbc-64-bit).

### Verify Oracle is running

```powershell
lsnrctl status
```

Expected: listener running on port `1521`.

---

## 🗄️ Database Setup

Execute scripts in **Oracle SQL Developer** in this order:

| # | Script | Purpose |
|---|--------|---------|
| 1 | `sql/full_oracle_schema.sql` | Core tables *(EMPLOYEE, CLIENT, STOCK, FACTURE…)* |
| 2 | `sql/stock_oracle.sql` | Stock module *(if not in full schema)* |
| 3 | `sql/equipement_oracle.sql` | Equipment module |
| 4 | `sql/stock_ai_analytics_oracle.sql` | Stock AI analytics |
| 5 | `sql/finance_ai_oracle.sql` | Finance fraud & recommendations |
| 6 | `sql/payroll_ai_oracle.sql` | Payroll AI tables |
| 7 | `sql/fidelite_oracle.sql` | Customer loyalty |
| 8 | `sql/hr_payroll_sanctions_oracle.sql` | HR sanctions & rewards |
| 9 | `sql/hr_overtime_oracle.sql` | Overtime tracking |
| 10 | `sql/facture_fournisseur_link_oracle.sql` | Supplier invoice links |

Verify tables were created:

```sql
SELECT table_name FROM user_tables ORDER BY table_name;
```

> Some AI tables are also auto-created on first launch via `FinanceAiDatabase::ensureTables` and `PayrollAiDatabase::ensureTables`.

---

## ⚙️ Configuration

The application loads `.env` at startup from: current directory → executable folder → parent directories *(up to 8 levels)*. System environment variables are also supported.

### Database variables

| Variable | Required | Default | Description |
|----------|----------|---------|-------------|
| `ZITOUNATECH_DB_USER` | **Yes** | *(dev fallback in code)* | Oracle username |
| `ZITOUNATECH_DB_PASSWORD` | **Yes** | *(dev fallback in code)* | Oracle password |
| `ZITOUNATECH_DB_DSN` | Recommended | — | ODBC DSN name *(e.g. `zitounatech`)* |
| `ZITOUNATECH_DB_ODBC_CONNECT` | No | — | Full ODBC connection string |
| `ZITOUNATECH_DB_DRIVER` | No | `Oracle in XE` | ODBC driver name |
| `ZITOUNATECH_DB_DBQ` | No | `localhost:1521/XE` | Oracle DBQ descriptor |

**Example — explicit ODBC string:**

```env
ZITOUNATECH_DB_ODBC_CONNECT=Driver={Oracle in XE};DBQ=localhost:1521/XE;
ZITOUNATECH_DB_USER=your_oracle_user
ZITOUNATECH_DB_PASSWORD=your_oracle_password
```

### AI / LLM variables *(optional)*

| Variable | Default | Description |
|----------|---------|-------------|
| `HUGGINGFACE_API_KEY` | — | Hugging Face token *(Inference permission)* |
| `HUGGINGFACE_MODEL_ID` | `Qwen/Qwen2.5-7B-Instruct` | Chat model |
| `HUGGINGFACE_MODEL_URL` | Hugging Face router URL | Custom endpoint |
| `HUGGINGFACE_MODEL` | — | Model override *(loyalty module)* |
| `AI_CHAT_API_KEY` | — | Preferred key for generic AI chat |
| `GROQ_API_KEY` | — | Alternative LLM provider |
| `ANTHROPIC_API_KEY` | — | Alternative LLM provider |
| `FOURNISSEUR_AI_API_KEY` | — | Supplier chat key |

### Invoice / QR hosting *(optional)*

| Variable | Description |
|----------|-------------|
| `ZITOUNATECH_INVOICE_BASE_URL` | Base URL for hosted invoices |
| `ZITOUNATECH_NETLIFY_SITE_URL` | Netlify site URL |
| `NETLIFY_SITE_URL` | Fallback Netlify URL |
| `ZITOUNATECH_NETLIFY_PUBLISH_DIR` | Local Netlify publish folder |
| `ZITOUNATECH_QR_HOST_IP` | Force LAN IP in QR codes |

### Complete `.env` example

See [`.env.example`](.env.example) — copy it to `.env` and fill in your values.

> ⚠️ **Never commit `.env`** to Git. It is listed in [`.gitignore`](.gitignore).

---

## 🔨 Build & Run

### Build commands

| Action | Command |
|--------|---------|
| Generate Makefiles | `qmake ZITOUNA_TEch.pro` |
| Debug build | `mingw32-make debug` |
| Release build | `mingw32-make release` |
| Clean | `mingw32-make clean` |

**Linked Qt modules:** `core gui widgets sql printsupport charts concurrent network svg serialport`

### Run from Qt Creator

1. Place `.env` in the project root.
2. Press **Run** — the app validates OpenSSL and Oracle ODBC on startup.

### Run from terminal

```powershell
cd C:\path\to\projet-qt\release
.\ZITOUNA_TEch.exe
```

### AI module navigation

| Feature | Path in application |
|---------|---------------------|
| Finance Intelligence | Finance → **Intelligence IA** |
| Finance AI chat | Finance → integrated assistant |
| Supplier invoice AI | Suppliers → **Factures & IA** |
| Payroll AI | Employees → **Analyse Facteurs RH** → **Paie & salaires** |
| Client loyalty | Clients → loyalty module |
| Stock predictions | Stocks → analytics dashboard |

---

## 📁 Project Structure

```
projet-qt/
├── main.cpp                         # Entry point: SSL, .env, DB connection
├── mainwindow.ui                    # Main UI (Qt Designer)
├── mainwindow.cpp                   # HR, equipment, production modules
├── mainwindow_clientsfinance.cpp    # Clients, suppliers, finance, loyalty
├── ZITOUNA_TEch.pro                 # ← Open this file in Qt Creator
│
├── connection.cpp / .h              # Oracle ODBC singleton
├── envloader.cpp / .h               # .env loader
├── DatabaseContext.h                # Shared DB patterns
│
├── sql/                             # Oracle DDL scripts
│   ├── full_oracle_schema.sql
│   ├── finance_ai_oracle.sql
│   ├── payroll_ai_oracle.sql
│   └── ...
│
├── *widget*.cpp / .h                # Feature UI modules
├── *engine*.cpp / .h                # Business logic engines
├── *aiclient*.cpp / .h              # Hugging Face HTTP clients
├── LlmClient*.cpp / .h               # Natural-language SQL assistants
│
├── arduinohandler.cpp / .h          # Serial IoT communication
├── arduino_main.ino                 # Fingerprint + PIN firmware
├── logo/                            # Brand assets
├── resources.qrc                    # Qt resources
├── .env.example                     # Environment template (safe to commit)
└── .gitignore                       # Git exclusions
```

> Open **only** `ZITOUNA_TEch.pro` at the repository root. Do not mix duplicate sources from other integration folders.

---

## 🔌 Arduino IoT Setup (Optional)

### Hardware

| Component | Connection |
|-----------|------------|
| Arduino UNO | USB to PC |
| AS608 fingerprint | RX=Pin 2, TX=Pin 3 |
| 16×2 I2C LCD | Address `0x27`, SDA=A4, SCL=A5 |
| 4×3 keypad | Rows: 9,8,7,6 — Cols: 10,4,13 |

### Firmware

1. Install Arduino libraries: **Keypad**, **LiquidCrystal_I2C**, **Adafruit Fingerprint Sensor Library**.
2. Open `arduino_main.ino` → board **Arduino UNO** → upload.
3. In ZitounaTech, select the COM port *(e.g. `COM3`)* and baud **9600** or **57600**.

---

## Testing

No automated test suite is included. Use this manual checklist:

- [ ] App starts without SSL error
- [ ] Oracle ODBC connection succeeds
- [ ] Employee CRUD works
- [ ] Client & invoice creation works
- [ ] Stock dashboard renders charts
- [ ] Finance Intelligence runs local analysis
- [ ] AI chat responds *(with `HUGGINGFACE_API_KEY`)*
- [ ] PDF / Excel export works
- [ ] Arduino PIN / fingerprint *(optional)*

---

## Deployment

### Windows bundle

```powershell
mkdir deploy
copy release\ZITOUNA_TEch.exe deploy\
cd deploy
C:\Qt\6.7.3\mingw_64\bin\windeployqt.exe ZITOUNA_TEch.exe --release
copy C:\Qt\6.7.3\mingw_64\bin\libssl-3-x64.dll .
copy C:\Qt\6.7.3\mingw_64\bin\libcrypto-3-x64.dll .
copy ..\.env .
```

Target machines require: Oracle ODBC driver + DSN, network access to Oracle, and internet for AI *(optional)*.

---

## 🛠️ Troubleshooting

<details>
<summary><strong>OpenSSL introuvable / SSL missing</strong></summary>

**Cause:** OpenSSL DLLs missing next to the executable.

```powershell
copy C:\Qt\6.7.3\mingw_64\bin\libssl-3-x64.dll release\
copy C:\Qt\6.7.3\mingw_64\bin\libcrypto-3-x64.dll release\
```

</details>

<details>
<summary><strong>Impossible d'ouvrir la connexion ODBC</strong></summary>

**Cause:** Wrong DSN, Oracle stopped, bad credentials, or 32-bit ODBC used instead of 64-bit.

1. Run `lsnrctl status` — confirm listener on port 1521.
2. Test DSN in **ODBC Data Sources (64-bit)** — `C:\Windows\System32\odbcad32.exe`.
3. Verify `.env` credentials match your Oracle user.
4. Try explicit connection string:

```env
ZITOUNATECH_DB_ODBC_CONNECT=Driver={Oracle in XE};DBQ=localhost:1521/XE;
```

</details>

<details>
<summary><strong>ORA-00942: table or view does not exist</strong></summary>

**Cause:** Schema scripts not executed.

**Fix:** Run `sql/full_oracle_schema.sql` then module scripts from [Database Setup](#-database-setup).

</details>

<details>
<summary><strong>Cle API Hugging Face introuvable</strong></summary>

**Cause:** `HUGGINGFACE_API_KEY` not set.

1. Create a token at [huggingface.co/settings/tokens](https://huggingface.co/settings/tokens) with **Inference** permission.
2. Add to `.env` and restart the app.

> Local scoring (fraud, HR, stock) works without the API key.

</details>

<details>
<summary><strong>Hugging Face HTTP 403 / model unavailable</strong></summary>

```env
HUGGINGFACE_MODEL_ID=mistralai/Mistral-7B-Instruct-v0.3
```

</details>

<details>
<summary><strong>Qt6Core.dll not found</strong></summary>

```powershell
C:\Qt\6.7.3\mingw_64\bin\windeployqt.exe release\ZITOUNA_TEch.exe
```

</details>

<details>
<summary><strong>Arduino COM port not detected</strong></summary>

1. Check Device Manager → Ports (COM & LPT).
2. Close Arduino Serial Monitor.
3. Re-upload `arduino_main.ino`.
4. Wait 2 s after USB connect before opening the port in the app.

</details>

<details>
<summary><strong>qmake / uic not found</strong></summary>

```powershell
$env:Path = "C:\Qt\6.7.3\mingw_64\bin;C:\Qt\Tools\mingw1120_64\bin;" + $env:Path
```

</details>

---

## Repository Branches

| Branch | Content |
|--------|---------|
| `integration` | **Full application** *(recommended)* |
| `main` | Stable baseline |
| `employee` | HR module |
| `clients` | Client management |
| `gestion-des-stocks` | Inventory module |
| `gestion_des_equipements` | Equipment module |
| `gestion_financiere` | Finance module |
| `Fournisseurs` | Supplier module |

---

## Contributors

Academic project — **ESPRIT**, integration finale, 2025–2026.

| Role | Team |
|------|------|
| **Institution** | ESPRIT — École Supérieure Privée d'Ingénierie et de Technologies |
| **Project** | ZitounaTech — Gestion intelligente de presse d'olive |
| **Domain** | Software Engineering · Intelligent Systems · Industry 4.0 |

> **Contributors:** Add team member names, GitHub usernames, and roles here before final ESPRIT publication.
>
> ```markdown
> | Name | GitHub | Role |
> |------|--------|------|
> | Your Name | @username | Backend / Oracle |
> | Your Name | @username | Qt UI / Integration |
> | Your Name | @username | AI / IoT |
> ```

**Repository:** [github.com/yassine5-kh/projet-qt](https://github.com/yassine5-kh/projet-qt)

---

## License

> **Placeholder — confirm with ESPRIT before publication.**

This project was developed as an **academic integration project** at ESPRIT.  
All rights reserved © 2025–2026 — ZitounaTech Team / ESPRIT.

For commercial use, redistribution, or ESPRIT organization publication, contact the project supervisors and institution.

---

## Additional Resources

| Resource | Description |
|----------|-------------|
| [`docs/`](docs/) | Architecture, UML diagrams, database schema, API notes |
| [`demo/`](demo/) | Screenshots, demo video link, presentation assets |
| [`.env.example`](.env.example) | Environment variable template |
| [`sql/`](sql/) | Oracle schema and module scripts |
| [`.gitignore`](.gitignore) | Git exclusions for secrets and build artifacts |

---

## Project Documentation (`docs/`)

| Document | Content |
|----------|---------|
| [docs/architecture.md](docs/architecture.md) | System layers, modules, data flow |
| [docs/database/schema.md](docs/database/schema.md) | Oracle tables, relationships, script order |
| [docs/database/erd.md](docs/database/erd.md) | Entity-Relationship Diagram |
| [docs/diagrams/use-case.md](docs/diagrams/use-case.md) | Use case diagram |
| [docs/diagrams/class-diagram.md](docs/diagrams/class-diagram.md) | Class / module diagram |
| [docs/diagrams/sequence-ai.md](docs/diagrams/sequence-ai.md) | AI & startup sequence diagrams |
| [docs/api.md](docs/api.md) | External integrations (Hugging Face, IoT) |

---

<div align="center">

### 🫒 *ZitounaTech — L'intelligence au service de la presse d'olive.*

**Pilotez votre presse. Anticipez l'avenir.**

*Projet académique · ESPRIT · 2025–2026*

</div>
