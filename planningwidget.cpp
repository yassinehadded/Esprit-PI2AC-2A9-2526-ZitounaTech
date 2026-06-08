#include "planningwidget.h"
#include "hrloadmetrics.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlDatabase>
#include <QTableWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QProgressBar>
#include <QTimer>
#include <QListWidget>
#include <QSqlQuery>

namespace {

static QString statusToString(LeaveManager::Status s)
{
    switch (s) {
    case LeaveManager::Pending:
        return QStringLiteral("En attente");
    case LeaveManager::Approved:
        return QStringLiteral("Approuvé");
    case LeaveManager::Rejected:
        return QStringLiteral("Refusé");
    }
    return QStringLiteral("En attente");
}

static QString statusColor(LeaveManager::Status s)
{
    switch (s) {
    case LeaveManager::Approved:
        return QStringLiteral("#2e7d32");
    case LeaveManager::Rejected:
        return QStringLiteral("#dc2626");
    case LeaveManager::Pending:
    default:
        return QStringLiteral("#f59e0b");
    }
}

} // namespace

PlanningWidget::PlanningWidget(QWidget *parent)
    : QWidget(parent)
{
    m_leaveMgr = new LeaveManager(this);
    connect(m_leaveMgr, &LeaveManager::leaveDataChanged, this, [this]() {
        renderLeaveHistory();
        // Recalcul automatique après validation/refus: le planning doit refléter les indisponibilités.
        if (!m_lastSchedule.employees.isEmpty() && !m_lastSchedule.days.isEmpty())
            onGenerateClicked();
    });

    buildUi();
    loadEmployees();
    renderLeaveHistory();
}

void PlanningWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    auto *card = new QFrame(this);
    card->setStyleSheet(QStringLiteral(
        "QFrame { background: #ffffff; border: 1px solid #dbe4ea; border-radius: 12px; }"
        "QLabel { color: #0f172a; }"
        "QPushButton { border-radius: 10px; padding: 10px 14px; font-weight: 700; }"
        "QPushButton#primaryBtn { background: #556B2F; color: white; }"
        "QPushButton#primaryBtn:hover { background: #4e612b; }"
        "QPushButton#secondaryBtn { background: #f8fafc; border: 1px solid #dbe4ea; color: #0f172a; }"
        "QPushButton#secondaryBtn:hover { background: #eef2f7; }"
        "QTableWidget { background: #ffffff; border: 1px solid #dbe4ea; border-radius: 10px; gridline-color:#e5e7eb; }"
        "QHeaderView::section { background: #f8fafc; border: 1px solid #e5e7eb; padding: 8px; font-weight: 700; }"
        "QTextEdit { background: #ffffff; border: 1px solid #dbe4ea; border-radius: 10px; padding: 8px; }"
        "QComboBox, QDateEdit { background: #ffffff; border: 1px solid #dbe4ea; border-radius: 8px; padding: 6px 10px; min-height: 34px; }"));

    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(16, 14, 16, 16);
    lay->setSpacing(10);

    m_title = new QLabel(tr("<b>Planification Intelligente</b>"), card);
    QFont tf = m_title->font();
    tf.setPointSizeF(tf.pointSizeF() + 2.0);
    m_title->setFont(tf);
    lay->addWidget(m_title);

    m_hint = new QLabel(tr("Génération automatique de planning (tâches ↔ compétences) avec gestion des congés, détection de conflits et équilibrage de charge."), card);
    m_hint->setWordWrap(true);
    m_hint->setStyleSheet(QStringLiteral("QLabel { color: #475569; font-size: 12px; }"));
    lay->addWidget(m_hint);

    // Actions
    auto *actions = new QHBoxLayout();
    actions->setSpacing(10);
    actions->addWidget(new QLabel(tr("Semaine du :"), card));
    m_weekStartEdit = new QDateEdit(QDate::currentDate(), card);
    m_weekStartEdit->setCalendarPopup(true);
    actions->addWidget(m_weekStartEdit);
    actions->addStretch();

    m_generateBtn = new QPushButton(tr("Générer Planning"), card);
    m_generateBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_generateBtn->setCursor(Qt::PointingHandCursor);
    connect(m_generateBtn, &QPushButton::clicked, this, &PlanningWidget::onGenerateClicked);

    m_optimizeBtn = new QPushButton(tr("Optimiser Planning"), card);
    m_optimizeBtn->setObjectName(QStringLiteral("secondaryBtn"));
    m_optimizeBtn->setCursor(Qt::PointingHandCursor);
    connect(m_optimizeBtn, &QPushButton::clicked, this, &PlanningWidget::onOptimizeClicked);

    m_acceptPlanningBtn = new QPushButton(tr("✅ Valider & Assigner"), card);
    m_acceptPlanningBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_acceptPlanningBtn->setCursor(Qt::PointingHandCursor);
    m_acceptPlanningBtn->setStyleSheet(QStringLiteral("background-color: #16a34a;"));
    connect(m_acceptPlanningBtn, &QPushButton::clicked, this, &PlanningWidget::onAcceptPlanningClicked);

    actions->addWidget(m_acceptPlanningBtn);
    actions->addWidget(m_optimizeBtn);
    actions->addWidget(m_generateBtn);
    lay->addLayout(actions);

    // Planning table
    lay->addWidget(new QLabel(tr("<b>Planning (vue tableau)</b>"), card));
    m_scheduleTable = new QTableWidget(card);
    m_scheduleTable->setMinimumHeight(220);
    m_scheduleTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_scheduleTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_scheduleTable->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_scheduleTable->horizontalHeader()->setStretchLastSection(true);
    m_scheduleTable->verticalHeader()->setDefaultSectionSize(56);
    lay->addWidget(m_scheduleTable);

    // AI Insights Panel
    m_aiPanel = new QFrame(card);
    m_aiPanel->setStyleSheet(QStringLiteral(
        "QFrame { background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 12px; }"
        "QLabel { color: #0f172a; font-family: 'Segoe UI', sans-serif; }"
        "QProgressBar { border: none; background: #e2e8f0; border-radius: 4px; height: 8px; text-align: center; color: transparent; }"
        "QProgressBar::chunk { background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #3b82f6, stop:1 #8b5cf6); border-radius: 4px; }"
        "QListWidget { background: transparent; border: none; font-family: Consolas, monospace; font-size: 12px; color: #334155; }"
    ));
    auto *aiLay = new QVBoxLayout(m_aiPanel);
    aiLay->setContentsMargins(16, 16, 16, 16);
    aiLay->setSpacing(12);

    auto *aiHeaderLay = new QHBoxLayout();
    auto *aiTitleIcon = new QLabel(QStringLiteral("🧠 <b>AI Insights & Optimization Engine</b>"), m_aiPanel);
    aiTitleIcon->setStyleSheet(QStringLiteral("font-size: 14px; color: #1e293b;"));
    aiHeaderLay->addWidget(aiTitleIcon);
    aiHeaderLay->addStretch();
    aiLay->addLayout(aiHeaderLay);

    // KPI Cards Layout
    auto *metricsLay = new QHBoxLayout();
    metricsLay->setSpacing(16);
    
    auto createMetricCard = [this, metricsLay](const QString &title, QLabel *&valueLabel, const QString &defaultVal) {
        auto *c = new QFrame(m_aiPanel);
        c->setStyleSheet(QStringLiteral("QFrame { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 8px; }"));
        auto *l = new QVBoxLayout(c);
        l->setContentsMargins(12, 10, 12, 10);
        auto *tLab = new QLabel(title, c);
        tLab->setStyleSheet(QStringLiteral("font-size: 11px; color: #64748b; font-weight: 600; text-transform: uppercase; border: none; background: transparent;"));
        valueLabel = new QLabel(defaultVal, c);
        valueLabel->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold; color: #0f172a; border: none; background: transparent;"));
        l->addWidget(tLab);
        l->addWidget(valueLabel);
        metricsLay->addWidget(c);
    };

    createMetricCard(tr("Qualité Planning"), m_qualityLabel, QStringLiteral("--%"));
    createMetricCard(tr("Indice Fatigue"), m_fatigueLabel, QStringLiteral("--%"));
    createMetricCard(tr("Confiance IA"), m_confidenceLabel, QStringLiteral("--%"));
    aiLay->addLayout(metricsLay);

    // Progress bar for optimization
    m_optProgress = new QProgressBar(m_aiPanel);
    m_optProgress->setRange(0, 100);
    m_optProgress->setValue(0);
    m_optProgress->setFixedHeight(8);
    m_optProgress->setVisible(false);
    aiLay->addWidget(m_optProgress);

    // AI Logic Log
    m_aiLogView = new QListWidget(m_aiPanel);
    m_aiLogView->setMinimumHeight(120);
    m_aiLogView->setSelectionMode(QAbstractItemView::NoSelection);
    m_aiLogView->setFocusPolicy(Qt::NoFocus);
    aiLay->addWidget(m_aiLogView);

    lay->addWidget(m_aiPanel);
    
    // Animation timer setup
    m_optTimer = new QTimer(this);
    m_optTimer->setInterval(200); // 200ms per step
    connect(m_optTimer, &QTimer::timeout, this, &PlanningWidget::advanceOptimization);

    // Congés section
    lay->addWidget(new QLabel(tr("<b>Gestion des Congés</b>"), card));
    auto *leaveGrid = new QGridLayout();
    leaveGrid->setHorizontalSpacing(10);
    leaveGrid->setVerticalSpacing(8);

    m_leaveEmployeeCombo = new QComboBox(card);
    m_leaveStartEdit = new QDateEdit(QDate::currentDate(), card);
    m_leaveEndEdit = new QDateEdit(QDate::currentDate(), card);
    m_leaveStartEdit->setCalendarPopup(true);
    m_leaveEndEdit->setCalendarPopup(true);
    m_addLeaveBtn = new QPushButton(tr("Demander Congé"), card);
    m_addLeaveBtn->setObjectName(QStringLiteral("secondaryBtn"));
    m_addLeaveBtn->setCursor(Qt::PointingHandCursor);
    connect(m_addLeaveBtn, &QPushButton::clicked, this, &PlanningWidget::onAddLeaveClicked);

    leaveGrid->addWidget(new QLabel(tr("Employé :"), card), 0, 0);
    leaveGrid->addWidget(m_leaveEmployeeCombo, 0, 1);
    leaveGrid->addWidget(new QLabel(tr("Du :"), card), 0, 2);
    leaveGrid->addWidget(m_leaveStartEdit, 0, 3);
    leaveGrid->addWidget(new QLabel(tr("Au :"), card), 0, 4);
    leaveGrid->addWidget(m_leaveEndEdit, 0, 5);
    leaveGrid->addWidget(m_addLeaveBtn, 0, 6);
    lay->addLayout(leaveGrid);

    auto *approveRow = new QHBoxLayout();
    approveRow->addStretch();
    m_approveBtn = new QPushButton(tr("Approuver"), card);
    m_approveBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_approveBtn->setCursor(Qt::PointingHandCursor);
    connect(m_approveBtn, &QPushButton::clicked, this, &PlanningWidget::onApproveLeaveClicked);
    m_rejectBtn = new QPushButton(tr("Refuser"), card);
    m_rejectBtn->setObjectName(QStringLiteral("secondaryBtn"));
    m_rejectBtn->setCursor(Qt::PointingHandCursor);
    connect(m_rejectBtn, &QPushButton::clicked, this, &PlanningWidget::onRejectLeaveClicked);
    approveRow->addWidget(m_rejectBtn);
    approveRow->addWidget(m_approveBtn);
    lay->addLayout(approveRow);

    // Panneau recommandation IA (pour aider le manager à décider)
    auto *aiTitle = new QLabel(tr("<b>Recommandation IA (congé)</b>"), card);
    aiTitle->setStyleSheet(QStringLiteral("QLabel { color: #0f172a; }"));
    lay->addWidget(aiTitle);

    m_leaveAiLabel = new QLabel(tr("Sélectionnez une demande pour voir la recommandation."), card);
    m_leaveAiLabel->setWordWrap(true);
    m_leaveAiLabel->setStyleSheet(QStringLiteral("QLabel { color: #475569; }"));
    lay->addWidget(m_leaveAiLabel);

    m_leaveAiDetail = new QTextEdit(card);
    m_leaveAiDetail->setReadOnly(true);
    m_leaveAiDetail->setMinimumHeight(70);
    lay->addWidget(m_leaveAiDetail);

    m_leaveHistoryTable = new QTableWidget(card);
    m_leaveHistoryTable->setColumnCount(6);
    m_leaveHistoryTable->setHorizontalHeaderLabels(
        {tr("ID"), tr("Employé"), tr("Du"), tr("Au"), tr("Statut"), tr("Raison")});
    m_leaveHistoryTable->setColumnHidden(0, true);
    m_leaveHistoryTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_leaveHistoryTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_leaveHistoryTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_leaveHistoryTable->verticalHeader()->setDefaultSectionSize(46);
    m_leaveHistoryTable->horizontalHeader()->setStretchLastSection(true);
    connect(m_leaveHistoryTable, &QTableWidget::itemSelectionChanged, this, &PlanningWidget::onLeaveSelectionChanged);
    lay->addWidget(m_leaveHistoryTable);

    root->addWidget(card);
}

void PlanningWidget::loadEmployees()
{
    m_leaveEmployeeCombo->clear();

    bool ok = false;
    QVector<SchedulingEngine::Employee> employees = m_engine.inferEmployeesFromDb(&ok);

    if (!ok || employees.isEmpty()) {
        // fallback si pas de BD: mini équipe simulée
        employees = {
            {1, QStringLiteral("Employé A"), QStringLiteral("Production"), QStringLiteral("Opérateur"), {QStringLiteral("Conduite presse"), QStringLiteral("Sécurité machine")}, 40},
            {2, QStringLiteral("Employé B"), QStringLiteral("Qualité"), QStringLiteral("Contrôleur"), {QStringLiteral("HACCP"), QStringLiteral("Contrôle qualité"), QStringLiteral("Traçabilité")}, 40},
            {3, QStringLiteral("Employé C"), QStringLiteral("Maintenance"), QStringLiteral("Technicien"), {QStringLiteral("Maintenance 1er niveau"), QStringLiteral("Diagnostic")}, 40},
        };
    }

    // Remplir combo + stocker la liste dans le dernier schedule (pour la génération)
    m_lastSchedule.employees = employees;
    for (const auto &e : employees) {
        m_leaveEmployeeCombo->addItem(QStringLiteral("%1 — %2").arg(e.name, e.poste), e.id);
    }
}

int PlanningWidget::selectedEmployeeId() const
{
    return m_leaveEmployeeCombo ? m_leaveEmployeeCombo->currentData().toInt() : -1;
}

QString PlanningWidget::selectedEmployeeName() const
{
    if (!m_leaveEmployeeCombo)
        return QString();
    const QString label = m_leaveEmployeeCombo->currentText();
    const int sep = label.indexOf(QStringLiteral(" — "));
    return sep > 0 ? label.left(sep) : label;
}

int PlanningWidget::selectedLeaveRequestId() const
{
    if (!m_leaveHistoryTable)
        return -1;
    const int row = m_leaveHistoryTable->currentRow();
    if (row < 0)
        return -1;
    return m_leaveHistoryTable->item(row, 0)->text().toInt();
}

void PlanningWidget::onGenerateClicked()
{
    if (m_lastSchedule.employees.isEmpty())
        loadEmployees();

    const QVector<SchedulingEngine::Task> tasks = m_engine.defaultTasksForOlivePress();
    const QDate ws = m_weekStartEdit ? m_weekStartEdit->date() : QDate::currentDate();

    m_lastSchedule = m_engine.generateWeekSchedule(m_lastSchedule.employees, tasks, ws, m_leaveMgr);
    renderSchedule(m_lastSchedule);
    renderAiInsights(m_lastSchedule);
}

void PlanningWidget::onOptimizeClicked()
{
    if (m_lastSchedule.employees.isEmpty() || m_lastSchedule.days.isEmpty()) {
        onGenerateClicked();
        return;
    }
    
    // Démarrer la simulation d'optimisation
    m_generateBtn->setEnabled(false);
    m_optimizeBtn->setEnabled(false);
    if (m_addLeaveBtn) m_addLeaveBtn->setEnabled(false);
    if (m_approveBtn) m_approveBtn->setEnabled(false);
    if (m_rejectBtn) m_rejectBtn->setEnabled(false);
    
    m_optProgress->setVisible(true);
    m_optProgress->setValue(0);
    m_aiLogView->clear();
    m_aiLogView->addItem(QStringLiteral("[SYSTEM] Démarrage du moteur heuristique d'optimisation IA..."));
    
    m_optStep = 0;
    m_optTimer->start();
}

void PlanningWidget::advanceOptimization()
{
    m_optStep += 12;
    m_optProgress->setValue(qMin(100, m_optStep));
    
    if (m_optStep == 24) {
        m_aiLogView->addItem(QStringLiteral("> Analyse des historiques de charge de travail et de la fatigue..."));
    } else if (m_optStep == 48) {
        m_aiLogView->addItem(QStringLiteral("> Évaluation des contraintes multi-compétences et congés..."));
    } else if (m_optStep == 72) {
        m_aiLogView->addItem(QStringLiteral("> Redistribution heuristique des tâches et prévention des surcharges..."));
    } else if (m_optStep == 84) {
        m_aiLogView->addItem(QStringLiteral("> Lissage des affectations et validation du planning final..."));
    } else if (m_optStep >= 100) {
        m_optTimer->stop();
        m_optProgress->setVisible(false);
        
        // Exécuter l'optimisation réelle (enrichie des métriques IA)
        m_lastSchedule = m_engine.optimizeSchedule(m_lastSchedule, m_leaveMgr);
        renderSchedule(m_lastSchedule);
        renderAiInsights(m_lastSchedule);
        
        m_generateBtn->setEnabled(true);
        m_optimizeBtn->setEnabled(true);
        if (m_addLeaveBtn) m_addLeaveBtn->setEnabled(true);
        if (m_approveBtn) m_approveBtn->setEnabled(true);
        if (m_rejectBtn) m_rejectBtn->setEnabled(true);
    }
    m_aiLogView->scrollToBottom();
}

void PlanningWidget::onAcceptPlanningClicked()
{
    if (m_lastSchedule.assignments.isEmpty()) {
        QMessageBox::information(this, tr("Planning"), tr("Aucune tâche à assigner. Veuillez générer le planning d'abord."));
        return;
    }

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        QMessageBox::warning(this, tr("Erreur"), tr("Base de données non connectée."));
        return;
    }

    QSqlQuery qId(db);
    int nextId = 1;
    if (qId.exec(QStringLiteral("SELECT NVL(MAX(ID_TASK), 0) FROM HR_TASKS")) && qId.next()) {
        nextId = qId.value(0).toInt() + 1;
    }

    int insertedCount = 0;
    for (const auto &a : m_lastSchedule.assignments) {
        if (a.employeeId <= 0 || a.onLeave) continue;

        const QString statusStr =
            (a.day < QDate::currentDate()) ? QStringLiteral("OVERDUE") : QStringLiteral("PENDING");

        QSqlQuery q(db);
        q.prepare(QStringLiteral("INSERT INTO HR_TASKS (ID_TASK, ID_EMPLOYEE, TITLE, PRIORITY, DIFFICULTY, ASSIGNED_DATE, DEADLINE, STATUS) "
                                 "VALUES (:id, :emp, :title, :prio, :diff, SYSDATE, TO_DATE(:dl, 'YYYY-MM-DD'), :st)"));
        q.bindValue(QStringLiteral(":id"), nextId++);
        q.bindValue(QStringLiteral(":emp"), a.employeeId);
        q.bindValue(QStringLiteral(":title"), QStringLiteral("Plannifié: ") + a.task.name);
        
        QString prio = a.task.priority >= 4 ? QStringLiteral("HIGH") : (a.task.priority <= 2 ? QStringLiteral("LOW") : QStringLiteral("MEDIUM"));
        q.bindValue(QStringLiteral(":prio"), prio);
        q.bindValue(QStringLiteral(":diff"), a.task.priority); // using priority as a proxy for difficulty if none exists
        q.bindValue(QStringLiteral(":dl"), a.day.toString("yyyy-MM-dd"));
        q.bindValue(QStringLiteral(":st"), statusStr);
        
        if (q.exec()) {
            insertedCount++;
        }
    }

    QMessageBox::information(this, tr("Succès"), tr("%1 tâches ont été automatiquement assignées aux employés dans la base de données !").arg(insertedCount));
}

void PlanningWidget::renderSchedule(const SchedulingEngine::ScheduleResult &result)
{
    if (!m_scheduleTable)
        return;

    const int rows = result.employees.size();
    const int cols = result.days.size();
    m_scheduleTable->clear();
    m_scheduleTable->setRowCount(rows);
    m_scheduleTable->setColumnCount(cols + 1);

    QStringList headers;
    headers << tr("Employé");
    for (const QDate &d : result.days)
        headers << d.toString(QStringLiteral("ddd dd/MM"));
    m_scheduleTable->setHorizontalHeaderLabels(headers);

    for (int r = 0; r < rows; ++r) {
        const auto &e = result.employees.at(r);
        auto *it = new QTableWidgetItem(QStringLiteral("%1\n%2").arg(e.name, e.poste));
        it->setData(Qt::UserRole, e.id);
        m_scheduleTable->setItem(r, 0, it);
    }

    // Init cells
    for (int r = 0; r < rows; ++r) {
        const int eid = result.employees.at(r).id;
        for (int c = 0; c < cols; ++c) {
            const QDate day = result.days.at(c);
            auto *cell = new QTableWidgetItem();
            cell->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);

            // Congé -> gris
            if (m_leaveMgr && m_leaveMgr->isOnApprovedLeave(eid, day)) {
                cell->setText(tr("CONGÉ"));
                cell->setBackground(QColor("#e5e7eb"));
                cell->setForeground(QColor("#334155"));
                m_scheduleTable->setItem(r, c + 1, cell);
                continue;
            }

            cell->setText(tr("—"));
            cell->setBackground(QColor("#ffffff"));
            cell->setForeground(QColor("#0f172a"));
            m_scheduleTable->setItem(r, c + 1, cell);
        }
    }

    // Place assignments (simple: on concatène si plusieurs tâches)
    for (const auto &a : result.assignments) {
        if (a.employeeId <= 0 || a.onLeave)
            continue;

        int row = -1;
        for (int r = 0; r < rows; ++r) {
            if (result.employees.at(r).id == a.employeeId) {
                row = r;
                break;
            }
        }
        int col = -1;
        for (int c = 0; c < cols; ++c) {
            if (result.days.at(c) == a.day) {
                col = c;
                break;
            }
        }
        if (row < 0 || col < 0)
            continue;

        QTableWidgetItem *cell = m_scheduleTable->item(row, col + 1);
        QString txt = cell ? cell->text() : QString();
        if (txt == tr("—") || txt == tr("CONGÉ"))
            txt.clear();
        if (!txt.isEmpty())
            txt += QStringLiteral("\n");
        txt += QStringLiteral("• %1 (%2h)").arg(a.task.name).arg(a.task.durationHours);
        if (cell)
            cell->setText(txt);

        // Couleurs:
        // - vert si match bon
        // - rouge si surcharge ou match faible + warning
        const bool weak = a.matchScore < 0.5;
        if (a.overload || weak) {
            if (cell)
                cell->setBackground(QColor("#fee2e2")); // rouge clair
        } else {
            if (cell)
                cell->setBackground(QColor("#dcfce7")); // vert clair
        }
    }

    m_scheduleTable->resizeColumnsToContents();
    m_scheduleTable->horizontalHeader()->setStretchLastSection(true);
}

void PlanningWidget::renderAiInsights(const SchedulingEngine::ScheduleResult &result)
{
    if (!m_qualityLabel) return;
    
    // Update KPI Cards with coloring logic
    auto updateKpi = [](QLabel *label, double val, bool isFatigue) {
        label->setText(QString::number(val, 'f', 1) + QStringLiteral("%"));
        if (isFatigue) {
            if (val < 25.0) label->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold; color: #16a34a; border: none; background: transparent;")); // green
            else if (val < 45.0) label->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold; color: #ca8a04; border: none; background: transparent;")); // yellow
            else label->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold; color: #dc2626; border: none; background: transparent;")); // red
        } else {
            if (val >= 90.0) label->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold; color: #16a34a; border: none; background: transparent;"));
            else if (val >= 75.0) label->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold; color: #ca8a04; border: none; background: transparent;"));
            else label->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: bold; color: #dc2626; border: none; background: transparent;"));
        }
    };
    
    updateKpi(m_qualityLabel, result.qualityScore, false);
    updateKpi(m_fatigueLabel, result.fatigueIndex, true);
    updateKpi(m_confidenceLabel, result.confidenceScore, false);
    
    m_aiLogView->clear();
    
    // Avertissements globaux (ancien warnings)
    for (const QString &w : result.globalWarnings) {
        QListWidgetItem *item = new QListWidgetItem(QStringLiteral("⚠️ ") + w, m_aiLogView);
        item->setForeground(QColor("#dc2626"));
    }
    
    // Historique des décisions de l'IA
    for (const QString &log : result.aiReasoningLogs) {
        QListWidgetItem *item = new QListWidgetItem(log, m_aiLogView);
        if (log.startsWith(QStringLiteral("✓"))) item->setForeground(QColor("#16a34a")); // Vert succès
        else if (log.startsWith(QStringLiteral("⚡"))) item->setForeground(QColor("#d97706")); // Orange avertissement/action
        else if (log.startsWith(QStringLiteral("📈"))) item->setForeground(QColor("#2563eb")); // Bleu stat
        else if (log.startsWith(QStringLiteral("🎯"))) item->setForeground(QColor("#7c3aed")); // Violet focus
        else item->setForeground(QColor("#475569")); // Gris neutre (analyse)
    }
    
    m_aiLogView->scrollToBottom();
}

void PlanningWidget::onAddLeaveClicked()
{
    const int eid = selectedEmployeeId();
    const QString ename = selectedEmployeeName();
    const QDate d1 = m_leaveStartEdit ? m_leaveStartEdit->date() : QDate();
    const QDate d2 = m_leaveEndEdit ? m_leaveEndEdit->date() : QDate();

    QString err;
    const int id = m_leaveMgr->addRequest(eid, ename, d1, d2, QString(), &err);
    if (id < 0) {
        QMessageBox::warning(this, tr("Congé"), err.isEmpty() ? tr("Impossible d'ajouter la demande.") : err);
        return;
    }
    renderLeaveHistory();
}

void PlanningWidget::onApproveLeaveClicked()
{
    const int rid = selectedLeaveRequestId();
    if (rid < 0) {
        QMessageBox::information(this, tr("Congé"), tr("Sélectionnez une demande."));
        return;
    }
    m_leaveMgr->setStatus(rid, LeaveManager::Approved);
}

void PlanningWidget::onRejectLeaveClicked()
{
    const int rid = selectedLeaveRequestId();
    if (rid < 0) {
        QMessageBox::information(this, tr("Congé"), tr("Sélectionnez une demande."));
        return;
    }
    // "رفض" = refus
    m_leaveMgr->setStatus(rid, LeaveManager::Rejected);
}

void PlanningWidget::onLeaveSelectionChanged()
{
    if (!m_leaveMgr)
        return;
    const int rid = selectedLeaveRequestId();
    if (rid < 0) {
        updateLeaveAiPanel(nullptr);
        return;
    }
    const auto &reqs = m_leaveMgr->requests();
    for (const auto &r : reqs) {
        if (r.id == rid) {
            updateLeaveAiPanel(&r);
            return;
        }
    }
    updateLeaveAiPanel(nullptr);
}

void PlanningWidget::renderLeaveHistory()
{
    if (!m_leaveHistoryTable || !m_leaveMgr)
        return;

    const auto &reqs = m_leaveMgr->requests();
    m_leaveHistoryTable->setRowCount(0);
    int row = 0;
    for (const auto &r : reqs) {
        m_leaveHistoryTable->insertRow(row);
        m_leaveHistoryTable->setItem(row, 0, new QTableWidgetItem(QString::number(r.id)));
        m_leaveHistoryTable->setItem(row, 1, new QTableWidgetItem(r.employeeName));
        m_leaveHistoryTable->setItem(row, 2, new QTableWidgetItem(r.startDate.toString(QStringLiteral("dd/MM/yyyy"))));
        m_leaveHistoryTable->setItem(row, 3, new QTableWidgetItem(r.endDate.toString(QStringLiteral("dd/MM/yyyy"))));

        auto *st = new QTableWidgetItem(statusToString(r.status));
        st->setForeground(QColor(statusColor(r.status)));
        m_leaveHistoryTable->setItem(row, 4, st);
        m_leaveHistoryTable->setItem(row, 5, new QTableWidgetItem(r.reason));
        row++;
    }
    m_leaveHistoryTable->resizeColumnsToContents();
    m_leaveHistoryTable->horizontalHeader()->setStretchLastSection(true);
}

PlanningWidget::LeaveAiRecommendation PlanningWidget::recommendLeave(const LeaveManager::LeaveRequest &req) const
{
    LeaveAiRecommendation out;
    out.decision = QStringLiteral("Peut-être");
    out.confidence = 0.55;

    QSqlDatabase db = QSqlDatabase::database();
    double fatigue = 35.0;
    double productivity = 85.0;
    double otMonth = 0.0;
    double ot30 = 0.0;

    if (db.isOpen()) {
        fatigue = LeaveManager::fatigueHintForEmployee(req.employeeId);
        productivity = HrLoadMetrics::taskProductivityPercent(db, req.employeeId);
        HrLoadMetrics::overtimeHoursInCalendarMonth(db, req.employeeId, QDate::currentDate(), &otMonth);
        HrLoadMetrics::sumOvertimeHours(db,
                                        req.employeeId,
                                        QDate::currentDate().addDays(-30),
                                        QDate::currentDate(),
                                        &ot30);
    }
    
    // Identifier l'impact direct sur la semaine actuellement générée dans le planning
    int overlapDays = 0;
    int impactedTasks = 0;
    for (const auto &a : m_lastSchedule.assignments) {
        if (a.employeeId != req.employeeId || a.onLeave) continue;
        if (a.day >= req.startDate && a.day <= req.endDate) {
            overlapDays++;
            impactedTasks++;
        }
    }
    
    // Prise de décision IA
    double score = 0.5; // Neutre
    
    if (fatigue > 60.0) score += 0.40; // L'employé est épuisé, accepter le congé pour éviter le burn-out
    else if (fatigue > 40.0) score += 0.15; // Légère fatigue, c'est une bonne idée

    if (otMonth > 28.0 || ot30 > 42.0)
        score += 0.22; // surcharge HS forte → favoriser le repos
    else if (otMonth > 14.0)
        score += 0.08;
    
    if (productivity > 80.0) score += 0.20; // Récompense pour une bonne productivité
    else if (productivity < 50.0 && fatigue < 30.0) score -= 0.30; // L'employé ne produit pas assez et n'est pas fatigué -> Refuser
    
    if (overlapDays == 0) score += 0.20; // N'impacte pas le planning actuel
    else score -= (overlapDays * 0.10); // Pénalise si ça coupe des tâches prévues
    
    score = std::clamp(score, 0.0, 1.0);
    
    if (score >= 0.65) out.decision = QStringLiteral("Accepter");
    else if (score <= 0.35) out.decision = QStringLiteral("Refuser");
    else out.decision = QStringLiteral("Peut-être");
    
    out.confidence = db.isOpen() ? 0.88 : 0.52;
    out.reason = tr("Fatigue (RH+HS): %1% | Productivité (tâches): %2%\nHS mois en cours: %3 h — HS ~30j: %4 h\nTâches planning impactées: %5\n(L'IA combine charge réelle, HS et contraintes planning.)")
                     .arg(QString::number(fatigue, 'f', 0),
                          QString::number(productivity, 'f', 0),
                          QString::number(otMonth, 'f', 1),
                          QString::number(ot30, 'f', 1),
                          QString::number(impactedTasks));
                          
    return out;
}

void PlanningWidget::updateLeaveAiPanel(const LeaveManager::LeaveRequest *req)
{
    if (!m_leaveAiLabel || !m_leaveAiDetail) {
        return;
    }
    if (!req) {
        m_leaveAiLabel->setText(tr("Sélectionnez une demande pour voir la recommandation."));
        m_leaveAiLabel->setStyleSheet(QStringLiteral("QLabel { color: #475569; }"));
        m_leaveAiDetail->clear();
        return;
    }

    const LeaveAiRecommendation rec = recommendLeave(*req);
    const QString color = (rec.decision == QStringLiteral("Accepter")) ? QStringLiteral("#2e7d32")
        : (rec.decision == QStringLiteral("Refuser")) ? QStringLiteral("#dc2626")
        : QStringLiteral("#f59e0b");

    m_leaveAiLabel->setText(tr("Recommandation : <b style='color:%1'>%2</b>  (confiance: %3%)")
                                .arg(color,
                                     rec.decision,
                                     QString::number(rec.confidence * 100.0, 'f', 0)));
    m_leaveAiLabel->setStyleSheet(QStringLiteral("QLabel { color: #0f172a; }"));

    const QString detail = tr("Employé: %1\nPériode: %2 → %3\n\n%4")
                               .arg(req->employeeName,
                                    req->startDate.toString(QStringLiteral("dd/MM/yyyy")),
                                    req->endDate.toString(QStringLiteral("dd/MM/yyyy")),
                                    rec.reason);
    m_leaveAiDetail->setText(detail);
}

