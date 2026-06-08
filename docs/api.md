# API Documentation — ZitounaTech

## Public REST API

**Status: NOT APPLICABLE**

ZitounaTech is a **desktop Qt application**. It does not expose a public REST, GraphQL, or SOAP API for external clients.

---

## External Service Integrations

The application acts as an **HTTP client** to third-party services:

### Hugging Face Inference API

| Property | Value |
|----------|-------|
| **Purpose** | Finance AI, HR AI, recruitment, loyalty comments, stock briefs |
| **Authentication** | `HUGGINGFACE_API_KEY` in `.env` |
| **Default endpoint** | `https://router.huggingface.co/v1/chat/completions` |
| **Default model** | `Qwen/Qwen2.5-7B-Instruct` |
| **Client classes** | `FinanceAiClient`, `EmployeeAiClient`, `FideliteAiAnalyzer`, `LlmClient`, etc. |
| **Fallback** | Local scoring engines when API key is absent or request fails |

**Optional override variables:**

```env
HUGGINGFACE_MODEL_ID=your/model-id
HUGGINGFACE_MODEL_URL=https://router.huggingface.co/v1/chat/completions
```

### Alternative LLM providers (optional)

| Variable | Provider |
|----------|----------|
| `GROQ_API_KEY` | Groq |
| `ANTHROPIC_API_KEY` | Anthropic |
| `AI_CHAT_API_KEY` | Generic chat key (priority) |
| `FOURNISSEUR_AI_API_KEY` | Supplier module override |

---

## Internal Application Interfaces

| Interface | Type | Description |
|-----------|------|-------------|
| `Connection::createConnect()` | Database | Singleton Oracle ODBC connection |
| `EnvLoader::loadDotEnvAuto()` | Config | Loads `.env` at startup |
| `ArduinoHandler::open()` | Serial IoT | Opens COM port for PIN/fingerprint |
| `FinanceAiDatabase::ensureTables()` | DDL | Auto-creates finance AI tables |
| `PayrollAiDatabase::ensureTables()` | DDL | Auto-creates payroll AI tables |

---

## Invoice QR / Netlify (Optional)

Optional hosting for invoice QR codes — configured via environment variables:

| Variable | Purpose |
|----------|---------|
| `ZITOUNATECH_INVOICE_BASE_URL` | Base URL for invoice pages |
| `ZITOUNATECH_NETLIFY_SITE_URL` | Netlify deployment URL |
| `ZITOUNATECH_QR_HOST_IP` | LAN IP override for QR generation |

This is a **publish-to-static-host** workflow, not an in-app REST server.

---

## Future API (Roadmap)

A public REST API is planned for a future SaaS version (see project README roadmap). It is **out of scope** for the current desktop integration submission.
