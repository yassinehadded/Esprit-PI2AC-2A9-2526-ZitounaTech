#include "hrfactorswidget.h"
#include "overtimewidget.h"
#include "payrollwidget.h"
#include "sanctionsrewardswidget.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QComboBox>
#include <QDateEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QLineEdit>
#include <QTextEdit>
#include <QProgressBar>
#include <QTableView>
#include <QStandardItemModel>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <QHeaderView>
#include <QTabWidget>
#include <QCalendarWidget>
#include <QDialog>
#include <QScrollArea>
#include <QFrame>
#include <QTimer>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QCheckBox>
#include <QFontMetrics>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QMessageBox>
#include <QDebug>
#include <algorithm>

namespace {

class StatusBadgeDelegate : public QStyledItemDelegate
{
public:
    explicit StatusBadgeDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        const QString status = index.data().toString().toUpper();
        if (status == QStringLiteral("PRESENT") || status == QStringLiteral("COMPLETED")) {
            option->backgroundBrush = QColor("#DCFCE7");
            option->palette.setColor(QPalette::Text, QColor("#166534"));
        } else if (status == QStringLiteral("ABSENT") || status == QStringLiteral("LATE") || status == QStringLiteral("OVERDUE")) {
            option->backgroundBrush = QColor("#FEE2E2");
            option->palette.setColor(QPalette::Text, QColor("#991B1B"));
        } else if (status == QStringLiteral("PENDING") || status == QStringLiteral("IN_PROGRESS")) {
            option->backgroundBrush = QColor("#FEF3C7");
            option->palette.setColor(QPalette::Text, QColor("#92400E"));
        }
    }
};

class MultiFilterProxyModel : public QSortFilterProxyModel
{
public:
    explicit MultiFilterProxyModel(QObject *parent = nullptr) : QSortFilterProxyModel(parent) {}

    QDate dateFilter;
    bool useDateFilter = false;
    int dateColumn = -1;
    QString employeeFilter;
    int employeeColumn = -1;
    QString statusFilter;
    int statusColumn = -1;
    QString searchText;
    QList<int> searchColumns;

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override
    {
        auto val = [&](int col) { return sourceModel()->index(sourceRow, col, sourceParent).data().toString(); };

        if (useDateFilter && dateColumn >= 0) {
            const QDate rowDate = QDate::fromString(val(dateColumn), QStringLiteral("dd/MM/yyyy"));
            if (rowDate.isValid() && rowDate != dateFilter) return false;
        }
        if (!employeeFilter.isEmpty() && employeeFilter != QStringLiteral("Tous") && employeeColumn >= 0) {
            if (!val(employeeColumn).contains(employeeFilter, Qt::CaseInsensitive)) return false;
        }
        if (!statusFilter.isEmpty() && statusFilter != QStringLiteral("Tous") && statusColumn >= 0) {
            if (val(statusColumn).compare(statusFilter, Qt::CaseInsensitive) != 0) return false;
        }
        if (!searchText.trimmed().isEmpty()) {
            bool any = false;
            for (int col : searchColumns) {
                if (val(col).contains(searchText, Qt::CaseInsensitive)) {
                    any = true;
                    break;
                }
            }
            if (!any) return false;
        }
        return true;
    }
};

}

HrFactorsWidget::HrFactorsWidget(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
    loadEmployees();
    loadRecentAttendance();
    loadPendingTasks();
}

HrFactorsWidget::~HrFactorsWidget() {}

void HrFactorsWidget::buildUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    
    QLabel *titleLabel = new QLabel(tr("<b>Plateforme de Suivi Opérationnel (Automatisé)</b>"), this);
    titleLabel->setStyleSheet(QStringLiteral("font-size: 20px; color: #0f172a; margin-bottom: 10px;"));
    mainLayout->addWidget(titleLabel);

    m_mainTabWidget = new QTabWidget(this);
    m_mainTabWidget->setStyleSheet(QStringLiteral(
        "QTabBar::tab { padding: 10px 20px; font-weight: bold; background: #f1f5f9; border: 1px solid #cbd5e1; border-bottom: none; border-top-left-radius: 6px; border-top-right-radius: 6px; }"
        "QTabBar::tab:selected { background: #ffffff; color: #2563eb; }"
        "QTabWidget::pane { border: 1px solid #cbd5e1; background: #ffffff; border-radius: 6px; border-top-left-radius: 0; }"
    ));
    
    // Tab 1: Attendance
    QWidget *attTab = new QWidget();
    buildAttendanceTab(attTab);
    m_mainTabWidget->addTab(attTab, tr("Présences & Pointage"));
    
    // Tab 2: Tasks
    QWidget *taskTab = new QWidget();
    buildTaskTab(taskTab);
    m_mainTabWidget->addTab(taskTab, tr("Gestion des Tâches"));
    
    // Tab 3: Analytics
    m_analyticsTabWidget = new QWidget();
    buildAnalyticsTab(m_analyticsTabWidget);
    m_mainTabWidget->addTab(m_analyticsTabWidget, tr("Tableau de Bord IA"));

    // Tab 4: Heures supplémentaires (paie + filtres + graphiques)
    auto *overtimeTab = new OvertimeWidget(this);
    m_mainTabWidget->addTab(overtimeTab, tr("Heures supplémentaires"));
    connect(overtimeTab, &OvertimeWidget::overtimeDatabaseChanged, this, &HrFactorsWidget::operationalHrDataChanged);
    connect(overtimeTab, &OvertimeWidget::overtimeDatabaseChanged, this, [this]() {
        if (!m_mainTabWidget || m_mainTabWidget->currentWidget() != m_analyticsTabWidget)
            return;
        const int empId = m_analyticsEmployeeCombo ? m_analyticsEmployeeCombo->currentData().toInt() : -1;
        if (empId > 0)
            refreshDashboard(empId);
    });

    auto *payrollTab = new PayrollWidget(this);
    m_mainTabWidget->addTab(payrollTab, tr("Paie & salaires"));
    connect(payrollTab, &PayrollWidget::payrollDataChanged, this, &HrFactorsWidget::operationalHrDataChanged);

    m_mainTabWidget->addTab(new SanctionsRewardsWidget(this), tr("Sanctions & récompenses"));

    mainLayout->addWidget(m_mainTabWidget);
    
    connect(m_mainTabWidget, &QTabWidget::currentChanged, this, [this](int index) {
        Q_UNUSED(index);
        if (m_mainTabWidget->currentWidget() == m_analyticsTabWidget) {
            int empId = m_analyticsEmployeeCombo->currentData().toInt();
            if (empId > 0) {
                refreshDashboard(empId);
            }
        }
    });
}

void HrFactorsWidget::buildAttendanceTab(QWidget *parent)
{
    auto *rootLay = new QVBoxLayout(parent);

    auto *topActions = new QHBoxLayout();
    m_openCalendarBtn = new QPushButton(tr("📅 Calendrier des Présences"));
    m_openCalendarBtn->setStyleSheet(QStringLiteral("background: #0ea5e9; color: white; padding: 8px 12px; border-radius: 8px; font-weight: bold;"));
    connect(m_openCalendarBtn, &QPushButton::clicked, this, &HrFactorsWidget::onOpenAttendanceCalendarClicked);
    topActions->addWidget(m_openCalendarBtn);
    topActions->addStretch();
    rootLay->addLayout(topActions);

    auto *lay = new QHBoxLayout();
    
    // Left: manual form + integrated calendar mode
    auto *leftStack = new QWidget(parent);
    auto *leftStackLay = new QVBoxLayout(leftStack);
    leftStackLay->setContentsMargins(0, 0, 0, 0);
    leftStackLay->setSpacing(8);
    m_attManualPanel = new QGroupBox(tr("Déclarer une Présence / Absence"), parent);
    auto *formLay = new QGridLayout(m_attManualPanel);
    
    m_attEmployeeCombo = new QComboBox();
    m_attDate = new QDateEdit(QDate::currentDate());
    m_attDate->setCalendarPopup(true);
    m_attStatusCombo = new QComboBox();
    m_attStatusCombo->addItems({QStringLiteral("PRESENT"), QStringLiteral("ABSENT"), QStringLiteral("LATE"), QStringLiteral("ON_LEAVE"), QStringLiteral("SICK")});
    m_attLateMinutes = new QSpinBox(); m_attLateMinutes->setRange(0, 480);
    m_attNotes = new QLineEdit();
    
    formLay->addWidget(new QLabel(tr("Employé :")), 0, 0); formLay->addWidget(m_attEmployeeCombo, 0, 1);
    formLay->addWidget(new QLabel(tr("Date :")), 1, 0); formLay->addWidget(m_attDate, 1, 1);
    formLay->addWidget(new QLabel(tr("Statut :")), 2, 0); formLay->addWidget(m_attStatusCombo, 2, 1);
    formLay->addWidget(new QLabel(tr("Retard (min) :")), 3, 0); formLay->addWidget(m_attLateMinutes, 3, 1);
    formLay->addWidget(new QLabel(tr("Notes :")), 4, 0); formLay->addWidget(m_attNotes, 4, 1);
    
    auto *saveBtn = new QPushButton(tr("Enregistrer"));
    saveBtn->setStyleSheet(QStringLiteral("background-color: #2563eb; color: white; padding: 8px; border-radius: 4px; font-weight: bold;"));
    connect(saveBtn, &QPushButton::clicked, this, &HrFactorsWidget::onSaveAttendanceClicked);
    formLay->addWidget(saveBtn, 5, 0, 1, 2);
    
    leftStackLay->addWidget(m_attManualPanel);

    m_attCalendarPanel = new QWidget(parent);
    auto *calLay = new QVBoxLayout(m_attCalendarPanel);
    m_attCalendar = new QCalendarWidget(m_attCalendarPanel);
    connect(m_attCalendar, &QCalendarWidget::selectionChanged, this, &HrFactorsWidget::onAttendanceCalendarDateChanged);
    calLay->addWidget(m_attCalendar);

    auto *bulkLay = new QHBoxLayout();
    auto *allPresent = new QPushButton(tr("Tout Présent"), m_attCalendarPanel);
    auto *allAbsent = new QPushButton(tr("Tout Absent"), m_attCalendarPanel);
    m_attCalendarToast = new QLabel(QString(), m_attCalendarPanel);
    m_attCalendarToast->setStyleSheet(QStringLiteral("color:#166534;font-weight:bold;"));
    bulkLay->addWidget(allPresent);
    bulkLay->addWidget(allAbsent);
    bulkLay->addStretch();
    bulkLay->addWidget(m_attCalendarToast);
    calLay->addLayout(bulkLay);

    m_attCalendarScroll = new QScrollArea(m_attCalendarPanel);
    m_attCalendarListHost = new QWidget(m_attCalendarScroll);
    m_attCalendarScroll->setWidget(m_attCalendarListHost);
    m_attCalendarScroll->setWidgetResizable(true);
    m_attCalendarScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    calLay->addWidget(m_attCalendarScroll, 1);

    connect(allPresent, &QPushButton::clicked, this, [this]() {
        if (!m_attCalendar) return;
        for (int i = 0; i < m_attEmployeeCombo->count(); ++i) {
            upsertAttendanceRecord(m_attEmployeeCombo->itemData(i).toInt(), m_attCalendar->selectedDate(), QStringLiteral("PRESENT"), 0, QString());
        }
        if (m_attCalendarToast) m_attCalendarToast->setText(tr("Tous marqués PRÉSENT"));
        QTimer::singleShot(1200, this, [this]() { if (m_attCalendarToast) m_attCalendarToast->clear(); });
        loadRecentAttendance();
        renderAttendanceCalendarList();
    });
    connect(allAbsent, &QPushButton::clicked, this, [this]() {
        if (!m_attCalendar) return;
        for (int i = 0; i < m_attEmployeeCombo->count(); ++i) {
            upsertAttendanceRecord(m_attEmployeeCombo->itemData(i).toInt(), m_attCalendar->selectedDate(), QStringLiteral("ABSENT"), 0, QString());
        }
        if (m_attCalendarToast) m_attCalendarToast->setText(tr("Tous marqués ABSENT"));
        QTimer::singleShot(1200, this, [this]() { if (m_attCalendarToast) m_attCalendarToast->clear(); });
        loadRecentAttendance();
        renderAttendanceCalendarList();
    });

    m_attCalendarMode = true;
    m_attCalendarPanel->setVisible(true);
    m_attManualPanel->setVisible(false);
    if (m_openCalendarBtn) {
        m_openCalendarBtn->setText(tr("🔄 Actualiser Vue Présence"));
    }
    leftStackLay->addWidget(m_attCalendarPanel);
    lay->addWidget(leftStack, 1);
    
    // Right: History Table + filters
    auto *histGrp = new QGroupBox(tr("Historique Récent"), parent);
    auto *histLay = new QVBoxLayout(histGrp);

    auto *filtersLay = new QHBoxLayout();
    m_attFilterDate = new QDateEdit(QDate::currentDate());
    m_attFilterDate->setCalendarPopup(true);
    m_attAllDatesCheck = new QCheckBox(tr("Toutes les dates"));
    m_attAllDatesCheck->setChecked(true);
    m_attFilterDate->setEnabled(false);
    m_attFilterEmployee = new QComboBox();
    m_attFilterEmployee->addItem(tr("Tous"));
    m_attFilterStatus = new QComboBox();
    m_attFilterStatus->addItems({tr("Tous"), QStringLiteral("PRESENT"), QStringLiteral("ABSENT"), QStringLiteral("LATE"), QStringLiteral("ON_LEAVE"), QStringLiteral("SICK")});
    m_attSearchEdit = new QLineEdit();
    m_attSearchEdit->setPlaceholderText(tr("Recherche instantanée..."));
    filtersLay->addWidget(new QLabel(tr("Date")));
    filtersLay->addWidget(m_attFilterDate);
    filtersLay->addWidget(m_attAllDatesCheck);
    filtersLay->addWidget(new QLabel(tr("Employé")));
    filtersLay->addWidget(m_attFilterEmployee);
    filtersLay->addWidget(new QLabel(tr("Statut")));
    filtersLay->addWidget(m_attFilterStatus);
    filtersLay->addWidget(m_attSearchEdit, 1);
    histLay->addLayout(filtersLay);

    m_attModel = new QStandardItemModel(this);
    m_attModel->setColumnCount(7);
    m_attModel->setHorizontalHeaderLabels({tr("ID"), tr("Date"), tr("Employé"), tr("Statut"), tr("Retard"), tr("Notes"), tr("Actions")});
    m_attProxy = new MultiFilterProxyModel(this);
    m_attProxy->setSourceModel(m_attModel);

    m_attTable = new QTableView();
    m_attTable->setModel(m_attProxy);
    m_attTable->setAlternatingRowColors(true);
    m_attTable->setSortingEnabled(true);
    m_attTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_attTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_attTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_attTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_attTable->horizontalHeader()->setStretchLastSection(true);
    m_attTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_attTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_attTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_attTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_attTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Interactive);
    m_attTable->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Interactive);
    m_attTable->setColumnHidden(0, true);
    m_attTable->setColumnHidden(5, true); // hide Notes for more horizontal space
    m_attTable->setColumnHidden(6, true); // hide Actions for more horizontal space
    m_attTable->setItemDelegateForColumn(3, new StatusBadgeDelegate(this));
    connect(m_attTable, &QTableView::doubleClicked, this, &HrFactorsWidget::onAttendanceTableDoubleClicked);
    connect(m_attFilterDate, &QDateEdit::dateChanged, this, &HrFactorsWidget::applyAttendanceFilters);
    connect(m_attAllDatesCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        if (m_attFilterDate) m_attFilterDate->setEnabled(!enabled);
        applyAttendanceFilters();
    });
    connect(m_attFilterEmployee, &QComboBox::currentTextChanged, this, &HrFactorsWidget::applyAttendanceFilters);
    connect(m_attFilterStatus, &QComboBox::currentTextChanged, this, &HrFactorsWidget::applyAttendanceFilters);
    connect(m_attSearchEdit, &QLineEdit::textChanged, this, &HrFactorsWidget::applyAttendanceFilters);

    histLay->addWidget(m_attTable);
    
    m_deleteAttBtn = new QPushButton(tr("❌ Supprimer Présence"));
    m_deleteAttBtn->setStyleSheet(QStringLiteral("background-color: #dc2626; color: white; padding: 6px; border-radius: 4px; font-weight: bold;"));
    connect(m_deleteAttBtn, &QPushButton::clicked, this, &HrFactorsWidget::onDeleteAttendanceClicked);
    histLay->addWidget(m_deleteAttBtn);
    
    lay->addWidget(histGrp, 2);
    rootLay->addLayout(lay);
}

void HrFactorsWidget::buildTaskTab(QWidget *parent)
{
    auto *lay = new QHBoxLayout(parent);
    
    // Left: Assign Task Form
    auto *formGrp = new QGroupBox(tr("Assigner une Nouvelle Tâche"), parent);
    auto *formLay = new QGridLayout(formGrp);
    
    m_taskTitle = new QLineEdit();
    m_taskEmployeeCombo = new QComboBox();
    m_taskDeadline = new QDateEdit(QDate::currentDate().addDays(1));
    m_taskDeadline->setCalendarPopup(true);
    m_taskPriority = new QComboBox();
    m_taskPriority->addItems({QStringLiteral("LOW"), QStringLiteral("MEDIUM"), QStringLiteral("HIGH"), QStringLiteral("CRITICAL")});
    m_taskDifficulty = new QSpinBox(); m_taskDifficulty->setRange(1, 5); m_taskDifficulty->setValue(3);
    
    formLay->addWidget(new QLabel(tr("Titre :")), 0, 0); formLay->addWidget(m_taskTitle, 0, 1);
    formLay->addWidget(new QLabel(tr("Employé :")), 1, 0); formLay->addWidget(m_taskEmployeeCombo, 1, 1);
    formLay->addWidget(new QLabel(tr("Date Limite :")), 2, 0); formLay->addWidget(m_taskDeadline, 2, 1);
    formLay->addWidget(new QLabel(tr("Priorité :")), 3, 0); formLay->addWidget(m_taskPriority, 3, 1);
    formLay->addWidget(new QLabel(tr("Difficulté (1-5) :")), 4, 0); formLay->addWidget(m_taskDifficulty, 4, 1);
    
    auto *assignBtn = new QPushButton(tr("Assigner Tâche"));
    assignBtn->setStyleSheet(QStringLiteral("background-color: #059669; color: white; padding: 8px; border-radius: 4px; font-weight: bold;"));
    connect(assignBtn, &QPushButton::clicked, this, &HrFactorsWidget::onAssignTaskClicked);
    formLay->addWidget(assignBtn, 5, 0, 1, 2);
    
    lay->addWidget(formGrp, 1);
    
    // Right: Kanban Table + filters
    auto *kanbanGrp = new QGroupBox(tr("Tâches En Cours / En Attente"), parent);
    auto *kanbanLay = new QVBoxLayout(kanbanGrp);

    auto *filterLay = new QHBoxLayout();
    m_taskFilterDate = new QDateEdit(QDate::currentDate());
    m_taskFilterDate->setCalendarPopup(true);
    m_taskAllDatesCheck = new QCheckBox(tr("Toutes les dates"));
    m_taskAllDatesCheck->setChecked(true);
    m_taskFilterDate->setEnabled(false);
    m_taskFilterStatus = new QComboBox();
    m_taskFilterStatus->addItems({tr("Tous"), QStringLiteral("PENDING"), QStringLiteral("IN_PROGRESS"), QStringLiteral("COMPLETED"), QStringLiteral("OVERDUE")});
    m_taskFilterEmployee = new QComboBox();
    m_taskFilterEmployee->addItem(tr("Tous"));
    m_taskSearchEdit = new QLineEdit();
    m_taskSearchEdit->setPlaceholderText(tr("Recherche tâche..."));
    filterLay->addWidget(new QLabel(tr("Date limite")));
    filterLay->addWidget(m_taskFilterDate);
    filterLay->addWidget(m_taskAllDatesCheck);
    filterLay->addWidget(new QLabel(tr("Statut")));
    filterLay->addWidget(m_taskFilterStatus);
    filterLay->addWidget(new QLabel(tr("Employé")));
    filterLay->addWidget(m_taskFilterEmployee);
    filterLay->addWidget(m_taskSearchEdit, 1);
    kanbanLay->addLayout(filterLay);

    m_taskModel = new QStandardItemModel(this);
    m_taskModel->setColumnCount(8);
    m_taskModel->setHorizontalHeaderLabels({tr("ID"), tr("Employé"), tr("Titre"), tr("Limite"), tr("Priorité"), tr("Difficulté"), tr("Statut"), tr("Progression")});
    m_taskProxy = new MultiFilterProxyModel(this);
    m_taskProxy->setSourceModel(m_taskModel);

    m_taskTable = new QTableView();
    m_taskTable->setModel(m_taskProxy);
    m_taskTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_taskTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_taskTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_taskTable->setAlternatingRowColors(true);
    m_taskTable->setSortingEnabled(true);
    m_taskTable->setItemDelegateForColumn(6, new StatusBadgeDelegate(this));
    connect(m_taskFilterDate, &QDateEdit::dateChanged, this, &HrFactorsWidget::applyTaskFilters);
    connect(m_taskAllDatesCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        if (m_taskFilterDate) m_taskFilterDate->setEnabled(!enabled);
        applyTaskFilters();
    });
    connect(m_taskFilterStatus, &QComboBox::currentTextChanged, this, &HrFactorsWidget::applyTaskFilters);
    connect(m_taskFilterEmployee, &QComboBox::currentTextChanged, this, &HrFactorsWidget::applyTaskFilters);
    connect(m_taskSearchEdit, &QLineEdit::textChanged, this, &HrFactorsWidget::applyTaskFilters);
    kanbanLay->addWidget(m_taskTable);
    
    auto *actionLay = new QHBoxLayout();
    auto *refreshBtn = new QPushButton(tr("Actualiser"));
    connect(refreshBtn, &QPushButton::clicked, this, &HrFactorsWidget::onRefreshTasksClicked);
    m_completeTaskBtn = new QPushButton(tr("Marquer Sélection comme Terminée"));
    m_completeTaskBtn->setStyleSheet(QStringLiteral("background-color: #16a34a; color: white; padding: 10px; font-weight: bold; border-radius: 4px;"));
    connect(m_completeTaskBtn, &QPushButton::clicked, this, &HrFactorsWidget::onCompleteTaskClicked);
    
    actionLay->addWidget(refreshBtn);
    actionLay->addStretch();
    actionLay->addWidget(m_completeTaskBtn);
    kanbanLay->addLayout(actionLay);
    
    lay->addWidget(kanbanGrp, 2);
}

void HrFactorsWidget::buildAnalyticsTab(QWidget *parent)
{
    auto *lay = new QVBoxLayout(parent);
    
    auto *topLay = new QHBoxLayout();
    topLay->addWidget(new QLabel(tr("Sélectionner Employé pour analyse IA :")));
    m_analyticsEmployeeCombo = new QComboBox();
    m_analyticsEmployeeCombo->setMinimumWidth(250);
    connect(m_analyticsEmployeeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &HrFactorsWidget::onAnalyticsEmployeeChanged);
    topLay->addWidget(m_analyticsEmployeeCombo);
    topLay->addStretch();
    lay->addLayout(topLay);
    
    auto *cardsLay = new QHBoxLayout();
    
    auto createStatCard = [this](const QString &title, QLabel *&valLabel, const QString &color) {
        auto *f = new QFrame();
        f->setStyleSheet(QStringLiteral("QFrame { background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 8px; }"));
        auto *l = new QVBoxLayout(f);
        auto *tl = new QLabel(title, f);
        tl->setStyleSheet(QStringLiteral("font-size: 12px; color: #64748b; font-weight: bold; text-transform: uppercase;"));
        valLabel = new QLabel(tr("--"), f);
        valLabel->setStyleSheet(QStringLiteral("font-size: 32px; font-weight: bold; color: ") + color + QStringLiteral(";"));
        l->addWidget(tl);
        l->addWidget(valLabel);
        return f;
    };
    
    cardsLay->addWidget(createStatCard(tr("Productivité"), m_productivityLabel, QStringLiteral("#2563eb")));
    cardsLay->addWidget(createStatCard(tr("Fiabilité"), m_reliabilityLabel, QStringLiteral("#0f172a")));
    cardsLay->addWidget(createStatCard(tr("Indice Fatigue"), m_fatigueLabel, QStringLiteral("#dc2626")));
    lay->addLayout(cardsLay);
    
    lay->addWidget(new QLabel(tr("<b>Prédiction de Performance Globale</b>")));
    m_predictionGauge = new QProgressBar();
    m_predictionGauge->setRange(0, 100);
    m_predictionGauge->setValue(0);
    m_predictionGauge->setTextVisible(true);
    m_predictionGauge->setStyleSheet(QStringLiteral("QProgressBar { border: 1px solid #e2e8f0; border-radius: 4px; text-align: center; font-weight: bold; font-size: 16px; height: 30px; } QProgressBar::chunk { background-color: #16a34a; }"));
    lay->addWidget(m_predictionGauge);
    
    lay->addWidget(new QLabel(tr("<b>IA Insights (Analyse Automatique des Événements)</b>")));
    m_aiInsightsLog = new QTextEdit();
    m_aiInsightsLog->setReadOnly(true);
    m_aiInsightsLog->setStyleSheet(QStringLiteral("QTextEdit { background: #f0fdf4; border: 1px solid #bbf7d0; border-radius: 8px; padding: 12px; font-size: 14px; color: #166534; }"));
    lay->addWidget(m_aiInsightsLog, 1);
}

void HrFactorsWidget::loadEmployees()
{
    m_attEmployeeCombo->clear();
    m_taskEmployeeCombo->clear();
    m_analyticsEmployeeCombo->clear();
    if (m_attFilterEmployee) {
        m_attFilterEmployee->clear();
        m_attFilterEmployee->addItem(tr("Tous"));
    }
    if (m_taskFilterEmployee) {
        m_taskFilterEmployee->clear();
        m_taskFilterEmployee->addItem(tr("Tous"));
    }
    
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;

    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT ID, NOM, DEPART FROM EMPLOYEE ORDER BY NOM"))) {
        while (q.next()) {
            int id = q.value(0).toInt();
            QString name = q.value(1).toString() + QStringLiteral(" (") + q.value(2).toString() + QStringLiteral(")");
            
            m_attEmployeeCombo->addItem(name, id);
            m_taskEmployeeCombo->addItem(name, id);
            m_analyticsEmployeeCombo->addItem(name, id);
            if (m_attFilterEmployee) m_attFilterEmployee->addItem(name, id);
            if (m_taskFilterEmployee) m_taskFilterEmployee->addItem(name, id);
        }
    }
    if (m_attCalendarMode) {
        renderAttendanceCalendarList();
    }
}

// ---------------- ATTENDANCE LOGIC ----------------

void HrFactorsWidget::onSaveAttendanceClicked()
{
    int empId = m_attEmployeeCombo->currentData().toInt();
    if (empId <= 0) return;
    
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;
    
    // Check if log already exists for date
    QSqlQuery checkQ(db);
    checkQ.prepare(QStringLiteral("SELECT ID_LOG FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id AND TO_CHAR(RECORD_DATE, 'YYYY-MM-DD') = :d"));
    checkQ.bindValue(QStringLiteral(":id"), empId);
    checkQ.bindValue(QStringLiteral(":d"), m_attDate->date().toString("yyyy-MM-dd"));
    
    if (checkQ.exec() && checkQ.next()) {
        QMessageBox::warning(this, tr("Conflit"), tr("Une déclaration de présence existe déjà pour cet employé à cette date."));
        return;
    }
    
    QSqlQuery qId(db);
    int nextId = 1;
    if (qId.exec(QStringLiteral("SELECT NVL(MAX(ID_LOG), 0) + 1 FROM HR_ATTENDANCE_LOG")) && qId.next()) {
        nextId = qId.value(0).toInt();
    }
    
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO HR_ATTENDANCE_LOG (ID_LOG, ID_EMPLOYEE, RECORD_DATE, STATUS, LATE_MINUTES, NOTES) "
                             "VALUES (:id, :emp, TO_DATE(:date, 'YYYY-MM-DD'), :stat, :late, :not)"));
    q.bindValue(QStringLiteral(":id"), nextId);
    q.bindValue(QStringLiteral(":emp"), empId);
    q.bindValue(QStringLiteral(":date"), m_attDate->date().toString("yyyy-MM-dd"));
    q.bindValue(QStringLiteral(":stat"), m_attStatusCombo->currentText());
    q.bindValue(QStringLiteral(":late"), m_attLateMinutes->value());
    q.bindValue(QStringLiteral(":not"), m_attNotes->text());
    
    if (q.exec()) {
        loadRecentAttendance();
        if (m_analyticsEmployeeCombo->currentData().toInt() == empId) {
            refreshDashboard(empId); // Auto update dashboard
        }
    } else {
        QMessageBox::critical(this, tr("Erreur SQL"), q.lastError().text());
    }
}

void HrFactorsWidget::loadRecentAttendance()
{
    if (!m_attModel) return;
    m_attModel->removeRows(0, m_attModel->rowCount());
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;
    
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT * FROM ("
                              "SELECT a.ID_LOG, a.RECORD_DATE, e.NOM, a.STATUS, a.LATE_MINUTES "
                              "FROM HR_ATTENDANCE_LOG a JOIN EMPLOYEE e ON a.ID_EMPLOYEE = e.ID "
                              "ORDER BY a.RECORD_DATE DESC"
                              ") WHERE ROWNUM <= 20"))) {
        int r = 0;
        while (q.next()) {
            QList<QStandardItem*> row;
            row << new QStandardItem(QString::number(q.value(0).toInt()));
            row << new QStandardItem(q.value(1).toDate().toString("dd/MM/yyyy"));
            row << new QStandardItem(q.value(2).toString());
            row << new QStandardItem(q.value(3).toString().trimmed().toUpper());
            row << new QStandardItem(QString::number(q.value(4).toInt()));
            row << new QStandardItem(QString());
            row << new QStandardItem(tr("Double-clic: éditer"));
            m_attModel->appendRow(row);
            r++;
        }
    }
    applyAttendanceFilters();
}

void HrFactorsWidget::onDeleteAttendanceClicked()
{
    if (!m_attTable || !m_attProxy) return;
    QModelIndex proxyIndex = m_attTable->currentIndex();
    if (!proxyIndex.isValid()) {
        QMessageBox::information(this, tr("Sélection"), tr("Veuillez sélectionner une ligne à supprimer."));
        return;
    }
    QModelIndex srcIndex = m_attProxy->mapToSource(proxyIndex);
    int idLog = m_attModel->item(srcIndex.row(), 0)->text().toInt();
    if (idLog <= 0) return;
    
    if (QMessageBox::question(this, tr("Confirmation"), tr("Voulez-vous vraiment supprimer cette déclaration ?")) != QMessageBox::Yes) {
        return;
    }
    
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;
    
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM HR_ATTENDANCE_LOG WHERE ID_LOG = :id"));
    q.bindValue(QStringLiteral(":id"), idLog);
    if (q.exec()) {
        loadRecentAttendance();
        int empId = m_analyticsEmployeeCombo->currentData().toInt();
        if (empId > 0) {
            refreshDashboard(empId);
        }
    } else {
        QMessageBox::critical(this, tr("Erreur"), tr("Impossible de supprimer la déclaration : ") + q.lastError().text());
    }
}

// ---------------- TASK LOGIC ----------------

void HrFactorsWidget::onAssignTaskClicked()
{
    if (m_taskTitle->text().isEmpty()) return;
    int empId = m_taskEmployeeCombo->currentData().toInt();
    
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;
    
    QSqlQuery qId(db);
    int nextId = 1;
    if (qId.exec(QStringLiteral("SELECT NVL(MAX(ID_TASK), 0) + 1 FROM HR_TASKS")) && qId.next()) {
        nextId = qId.value(0).toInt();
    }
    
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO HR_TASKS (ID_TASK, ID_EMPLOYEE, TITLE, PRIORITY, DIFFICULTY, ASSIGNED_DATE, DEADLINE, STATUS) "
                             "VALUES (:id, :emp, :title, :prio, :diff, SYSDATE, TO_DATE(:dl, 'YYYY-MM-DD'), 'PENDING')"));
    q.bindValue(QStringLiteral(":id"), nextId);
    q.bindValue(QStringLiteral(":emp"), empId);
    q.bindValue(QStringLiteral(":title"), m_taskTitle->text());
    q.bindValue(QStringLiteral(":prio"), m_taskPriority->currentText());
    q.bindValue(QStringLiteral(":diff"), m_taskDifficulty->value());
    q.bindValue(QStringLiteral(":dl"), m_taskDeadline->date().toString("yyyy-MM-dd"));
    
    if (q.exec()) {
        m_taskTitle->clear();
        loadPendingTasks();
        if (m_analyticsEmployeeCombo->currentData().toInt() == empId) {
            refreshDashboard(empId);
        }
    } else {
        QMessageBox::critical(this, tr("Erreur SQL"), q.lastError().text());
    }
}

void HrFactorsWidget::loadPendingTasks()
{
    if (!m_taskModel) return;
    m_taskModel->removeRows(0, m_taskModel->rowCount());
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;
    
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT t.ID_TASK, e.NOM, t.TITLE, t.DEADLINE, t.PRIORITY, t.DIFFICULTY, t.STATUS "
                              "FROM HR_TASKS t JOIN EMPLOYEE e ON t.ID_EMPLOYEE = e.ID "
                              "ORDER BY t.DEADLINE ASC"))) {
        while (q.next()) {
            const QDate deadline = q.value(3).toDate();
            QString status = q.value(6).toString().trimmed().toUpper();
            if (status != QStringLiteral("COMPLETED") && deadline < QDate::currentDate()) {
                status = QStringLiteral("OVERDUE");
            }
            QString progress = QStringLiteral("0%");
            if (status == QStringLiteral("COMPLETED")) progress = QStringLiteral("100%");
            else if (status == QStringLiteral("IN_PROGRESS")) progress = QStringLiteral("60%");
            else if (status == QStringLiteral("OVERDUE")) progress = QStringLiteral("20%");

            QList<QStandardItem*> row;
            row << new QStandardItem(q.value(0).toString());
            row << new QStandardItem(q.value(1).toString());
            row << new QStandardItem(q.value(2).toString());
            row << new QStandardItem(deadline.toString("dd/MM/yyyy"));
            row << new QStandardItem(q.value(4).toString().trimmed().toUpper());
            row << new QStandardItem(q.value(5).toString());
            row << new QStandardItem(status);
            row << new QStandardItem(progress);
            m_taskModel->appendRow(row);
        }
    }
    applyTaskFilters();
}

void HrFactorsWidget::onRefreshTasksClicked()
{
    loadPendingTasks();
}

void HrFactorsWidget::onCompleteTaskClicked()
{
    if (!m_taskTable || !m_taskProxy) return;
    QModelIndex proxyIndex = m_taskTable->currentIndex();
    if (!proxyIndex.isValid()) return;
    QModelIndex srcIndex = m_taskProxy->mapToSource(proxyIndex);
    int taskId = m_taskModel->item(srcIndex.row(), 0)->text().toInt();
    
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return;
    
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE HR_TASKS SET STATUS = 'COMPLETED' WHERE ID_TASK = :id"));
    q.bindValue(QStringLiteral(":id"), taskId);
    
    if (q.exec()) {
        loadPendingTasks();
        // Refresh dashboard if the currently viewed employee just finished a task
        int empId = m_analyticsEmployeeCombo->currentData().toInt();
        if (empId > 0) {
            refreshDashboard(empId); 
        }
    } else {
        QMessageBox::critical(this, tr("Erreur SQL"), q.lastError().text());
    }
}

void HrFactorsWidget::applyAttendanceFilters()
{
    auto *proxy = static_cast<MultiFilterProxyModel*>(m_attProxy);
    if (!proxy) return;
    proxy->employeeColumn = 2;
    proxy->statusColumn = 3;
    proxy->dateColumn = 1;
    proxy->searchColumns = {2, 3, 5};
    proxy->employeeFilter = m_attFilterEmployee ? m_attFilterEmployee->currentText() : QString();
    proxy->statusFilter = m_attFilterStatus ? m_attFilterStatus->currentText() : QString();
    proxy->searchText = m_attSearchEdit ? m_attSearchEdit->text() : QString();
    proxy->dateFilter = m_attFilterDate ? m_attFilterDate->date() : QDate();
    const bool allDates = m_attAllDatesCheck && m_attAllDatesCheck->isChecked();
    proxy->useDateFilter = !allDates && proxy->dateFilter.isValid();
    proxy->invalidate();
}

void HrFactorsWidget::applyTaskFilters()
{
    auto *proxy = static_cast<MultiFilterProxyModel*>(m_taskProxy);
    if (!proxy) return;
    proxy->employeeColumn = 1;
    proxy->statusColumn = 6;
    proxy->dateColumn = 3;
    proxy->searchColumns = {1, 2, 4, 6};
    proxy->employeeFilter = m_taskFilterEmployee ? m_taskFilterEmployee->currentText() : QString();
    proxy->statusFilter = m_taskFilterStatus ? m_taskFilterStatus->currentText() : QString();
    proxy->searchText = m_taskSearchEdit ? m_taskSearchEdit->text() : QString();
    proxy->dateFilter = m_taskFilterDate ? m_taskFilterDate->date() : QDate();
    const bool allDates = m_taskAllDatesCheck && m_taskAllDatesCheck->isChecked();
    proxy->useDateFilter = !allDates && proxy->dateFilter.isValid();
    proxy->invalidate();
}

bool HrFactorsWidget::upsertAttendanceRecord(int employeeId, const QDate &date, const QString &status, int lateMinutes, const QString &notes)
{
    if (employeeId <= 0 || !date.isValid()) return false;
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) return false;

    QSqlQuery checkQ(db);
    checkQ.prepare(QStringLiteral("SELECT ID_LOG FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id AND TO_CHAR(RECORD_DATE, 'YYYY-MM-DD') = :d"));
    checkQ.bindValue(QStringLiteral(":id"), employeeId);
    checkQ.bindValue(QStringLiteral(":d"), date.toString(QStringLiteral("yyyy-MM-dd")));
    if (checkQ.exec() && checkQ.next()) {
        QSqlQuery uq(db);
        uq.prepare(QStringLiteral("UPDATE HR_ATTENDANCE_LOG SET STATUS=:s, LATE_MINUTES=:l, NOTES=:n WHERE ID_LOG=:idlog"));
        uq.bindValue(QStringLiteral(":s"), status);
        uq.bindValue(QStringLiteral(":l"), lateMinutes);
        uq.bindValue(QStringLiteral(":n"), notes);
        uq.bindValue(QStringLiteral(":idlog"), checkQ.value(0).toInt());
        return uq.exec();
    }

    QSqlQuery qId(db);
    int nextId = 1;
    if (qId.exec(QStringLiteral("SELECT NVL(MAX(ID_LOG), 0) + 1 FROM HR_ATTENDANCE_LOG")) && qId.next()) {
        nextId = qId.value(0).toInt();
    }

    QSqlQuery iq(db);
    iq.prepare(QStringLiteral("INSERT INTO HR_ATTENDANCE_LOG (ID_LOG, ID_EMPLOYEE, RECORD_DATE, STATUS, LATE_MINUTES, NOTES) "
                              "VALUES (:id, :emp, TO_DATE(:date, 'YYYY-MM-DD'), :stat, :late, :not)"));
    iq.bindValue(QStringLiteral(":id"), nextId);
    iq.bindValue(QStringLiteral(":emp"), employeeId);
    iq.bindValue(QStringLiteral(":date"), date.toString(QStringLiteral("yyyy-MM-dd")));
    iq.bindValue(QStringLiteral(":stat"), status);
    iq.bindValue(QStringLiteral(":late"), lateMinutes);
    iq.bindValue(QStringLiteral(":not"), notes);
    return iq.exec();
}

void HrFactorsWidget::onAttendanceTableDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid() || !m_attProxy || !m_attModel) return;
    QModelIndex src = m_attProxy->mapToSource(index);
    const int row = src.row();
    const int idLog = m_attModel->item(row, 0)->text().toInt();
    if (idLog <= 0) return;

    QString currentNotes;
    QSqlDatabase db = QSqlDatabase::database();
    if (db.isOpen()) {
        QSqlQuery nq(db);
        nq.prepare(QStringLiteral("SELECT NVL(NOTES, '') FROM HR_ATTENDANCE_LOG WHERE ID_LOG=:id"));
        nq.bindValue(QStringLiteral(":id"), idLog);
        if (nq.exec() && nq.next()) {
            currentNotes = nq.value(0).toString();
        }
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Modifier présence"));
    auto *lay = new QFormLayout(&dlg);

    auto *status = new QComboBox(&dlg);
    status->addItems({QStringLiteral("PRESENT"), QStringLiteral("ABSENT"), QStringLiteral("LATE"), QStringLiteral("ON_LEAVE"), QStringLiteral("SICK")});
    status->setCurrentText(m_attModel->item(row, 3)->text());
    auto *late = new QSpinBox(&dlg);
    late->setRange(0, 480);
    late->setValue(m_attModel->item(row, 4)->text().toInt());
    auto *notes = new QLineEdit(currentNotes, &dlg);
    auto *date = new QDateEdit(QDate::fromString(m_attModel->item(row, 1)->text(), QStringLiteral("dd/MM/yyyy")), &dlg);
    date->setCalendarPopup(true);
    lay->addRow(tr("Statut"), status);
    lay->addRow(tr("Retard"), late);
    lay->addRow(tr("Note"), notes);
    lay->addRow(tr("Date"), date);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addRow(buttons);

    if (dlg.exec() != QDialog::Accepted) return;

    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE HR_ATTENDANCE_LOG SET STATUS=:s, LATE_MINUTES=:l, NOTES=:n, RECORD_DATE=TO_DATE(:d,'YYYY-MM-DD') WHERE ID_LOG=:id"));
    q.bindValue(QStringLiteral(":s"), status->currentText());
    q.bindValue(QStringLiteral(":l"), late->value());
    q.bindValue(QStringLiteral(":n"), notes->text());
    q.bindValue(QStringLiteral(":d"), date->date().toString(QStringLiteral("yyyy-MM-dd")));
    q.bindValue(QStringLiteral(":id"), idLog);
    if (q.exec()) {
        loadRecentAttendance();
    }
}

void HrFactorsWidget::onOpenAttendanceCalendarClicked()
{
    // In this UX mode, button-based attendance is the default and replaces manual form.
    m_attCalendarMode = true;
    if (m_attManualPanel) m_attManualPanel->setVisible(false);
    if (m_attCalendarPanel) m_attCalendarPanel->setVisible(true);
    renderAttendanceCalendarList();
}

void HrFactorsWidget::onAttendanceCalendarDateChanged()
{
    renderAttendanceCalendarList();
}

void HrFactorsWidget::renderAttendanceCalendarList()
{
    if (!m_attCalendarListHost || !m_attCalendar) return;
    QLayout *existing = m_attCalendarListHost->layout();
    if (existing) {
        while (QLayoutItem *item = existing->takeAt(0)) {
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }
        delete existing;
    }

    auto *rows = new QVBoxLayout(m_attCalendarListHost);
    rows->setContentsMargins(4, 4, 4, 4);
    rows->setSpacing(8);
    const QDate selectedDate = m_attCalendar->selectedDate();
    for (int i = 0; i < m_attEmployeeCombo->count(); ++i) {
        const int empId = m_attEmployeeCombo->itemData(i).toInt();
        const QString empName = m_attEmployeeCombo->itemText(i);
        auto *line = new QFrame(m_attCalendarListHost);
        line->setStyleSheet(QStringLiteral("QFrame{border:1px solid #e2e8f0;border-radius:10px;padding:8px;background:#f8fafc;}"));
        auto *vl = new QVBoxLayout(line);
        vl->setContentsMargins(8, 6, 8, 6);
        vl->setSpacing(6);
        auto *nameLabel = new QLabel(line);
        nameLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        nameLabel->setToolTip(empName);
        nameLabel->setStyleSheet(QStringLiteral("font-weight:600; color:#0f172a; background:transparent;"));
        const int availableNameWidth =
            qMax(180, (m_attCalendarScroll ? m_attCalendarScroll->viewport()->width() : 420) - 28);
        nameLabel->setText(QFontMetrics(nameLabel->font()).elidedText(empName, Qt::ElideRight, availableNameWidth));
        vl->addWidget(nameLabel);

        auto *hl = new QHBoxLayout();
        hl->setSpacing(8);
        hl->addStretch();
        auto addBtn = [&](const QString &label, const QString &color, const QString &status, int late) {
            auto *b = new QPushButton(label, line);
            b->setStyleSheet(QStringLiteral("background:%1;color:white;border-radius:6px;padding:6px 10px;").arg(color));
            b->setFixedWidth(90);
            connect(b, &QPushButton::clicked, this, [=]() {
                if (upsertAttendanceRecord(empId, selectedDate, status, late, QString())) {
                    if (m_attCalendarToast) m_attCalendarToast->setText(tr("Sauvegardé: %1 -> %2").arg(empName, status));
                    QTimer::singleShot(1200, this, [this]() { if (m_attCalendarToast) m_attCalendarToast->clear(); });
                    loadRecentAttendance();
                }
            });
            hl->addWidget(b);
        };
        addBtn(tr("PRÉSENT"), QStringLiteral("#16a34a"), QStringLiteral("PRESENT"), 0);
        addBtn(tr("ABSENT"), QStringLiteral("#dc2626"), QStringLiteral("ABSENT"), 0);
        addBtn(tr("RETARD"), QStringLiteral("#f59e0b"), QStringLiteral("LATE"), 10);
        hl->addStretch();
        vl->addLayout(hl);
        rows->addWidget(line);
    }
    rows->addStretch();
}

// ---------------- ANALYTICS LOGIC (AUTOMATED) ----------------

void HrFactorsWidget::onAnalyticsEmployeeChanged(int index)
{
    if (index < 0) return;
    refreshDashboard(m_analyticsEmployeeCombo->itemData(index).toInt());
}

double HrFactorsWidget::calculateReliability(int employeeId)
{
    QSqlDatabase db = QSqlDatabase::database();
    
    int totalLogs = 0;
    int presentLogs = 0;
    int totalLateMinutes = 0;
    
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT STATUS, LATE_MINUTES FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec()) {
        while (q.next()) {
            totalLogs++;
            QString status = q.value(0).toString().trimmed().toUpper();
            if (status == QStringLiteral("PRESENT")) {
                presentLogs++;
            }
            totalLateMinutes += q.value(1).toInt();
        }
    }
    
    double reliability = 85.0; // Baseline
    if (totalLogs > 0) {
        reliability = ((double)presentLogs / totalLogs) * 100.0;
    }
    
    // Penalize lateness (e.g. -1 point per 15 mins late overall, up to 25 points max)
    double latePenalty = (totalLateMinutes / 15.0);
    reliability -= std::min(latePenalty, 25.0);
    
    // Penalize overdue tasks
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM HR_TASKS WHERE ID_EMPLOYEE = :id AND TRIM(UPPER(STATUS)) != 'COMPLETED' AND DEADLINE < SYSDATE"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec() && q.next()) {
        int overdueTasks = q.value(0).toInt();
        reliability -= (overdueTasks * 5.0);
    }
    
    return std::clamp(reliability, 0.0, 100.0);
}

double HrFactorsWidget::calculateProductivity(int employeeId)
{
    QSqlDatabase db = QSqlDatabase::database();
    
    int expected = 0;
    int completed = 0;
    double points = 0.0;
    double maxPoints = 0.0;
    
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT STATUS, DIFFICULTY, DEADLINE FROM HR_TASKS WHERE ID_EMPLOYEE = :id"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec()) {
        while (q.next()) {
            QString status = q.value(0).toString().trimmed().toUpper();
            int diff = q.value(1).toInt();
            if (diff < 1) diff = 1;
            QDate deadline = q.value(2).toDate();
            
            if (status == QStringLiteral("COMPLETED")) {
                completed++;
                expected++;
                maxPoints += diff;
                points += diff;
            } else if (deadline < QDate::currentDate()) {
                // Task is overdue -> Should have been completed
                expected++;
                maxPoints += diff;
            }
        }
    }
    
    if (expected == 0) return 85.0; // Default good productivity if no completed or overdue tasks
    
    double productivity = (points / maxPoints) * 100.0;
    
    if (completed == expected && expected > 0) {
        productivity += 10.0; // Bonus for completing everything expected
    }
    
    return std::clamp(productivity, 0.0, 100.0);
}

double HrFactorsWidget::calculateFatigue(int employeeId)
{
    QSqlDatabase db = QSqlDatabase::database();
    double fatigue = 10.0; // Base resting fatigue
    
    // High priority pending tasks cause mental fatigue
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM HR_TASKS WHERE ID_EMPLOYEE = :id AND TRIM(UPPER(STATUS)) != 'COMPLETED' AND TRIM(UPPER(PRIORITY)) IN ('HIGH', 'CRITICAL')"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec() && q.next()) {
        fatigue += (q.value(0).toInt() * 15.0);
    }
    
    // Consecutive days present in the last 7 days (physical fatigue)
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id AND TRIM(UPPER(STATUS)) = 'PRESENT' AND RECORD_DATE >= SYSDATE - 7"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec() && q.next()) {
        int days = q.value(0).toInt();
        if (days > 5) fatigue += (days - 5) * 20.0; // Penalty for working > 5 days without rest
        else fatigue += days * 2.0;
    }

    // Heures supplémentaires récentes (fatigue / surcharge)
    q.prepare(QStringLiteral(
        "SELECT NVL(SUM(EXTRA_HOURS), 0) FROM HR_OVERTIME WHERE ID_EMPLOYEE = :id AND WORK_DATE >= SYSDATE - 30"));
    q.bindValue(QStringLiteral(":id"), employeeId);
    if (q.exec() && q.next()) {
        const double ot30 = q.value(0).toDouble();
        fatigue += std::min(ot30 * 1.5, 35.0);
    }
    
    return std::clamp(fatigue, 0.0, 100.0);
}

void HrFactorsWidget::refreshDashboard(int employeeId)
{
    if (employeeId <= 0) return;
    
    double rel = calculateReliability(employeeId);
    double prod = calculateProductivity(employeeId);
    double fat = calculateFatigue(employeeId);
    
    double baseScore = (prod * 0.6) + (rel * 0.4);
    
    double fatiguePenalty = 0.0;
    if (fat > 50.0) {
        fatiguePenalty = (fat - 50.0) * 0.5;
    }
    
    double pred = baseScore - fatiguePenalty;
    pred = std::clamp(pred, 0.0, 100.0);
    
    m_reliabilityLabel->setText(QString::number(rel, 'f', 1) + QStringLiteral(" %"));
    m_productivityLabel->setText(QString::number(prod, 'f', 1) + QStringLiteral(" %"));
    m_fatigueLabel->setText(QString::number(fat, 'f', 1) + QStringLiteral(" %"));
    
    m_predictionGauge->setValue(static_cast<int>(pred));
    if (pred >= 75) m_predictionGauge->setStyleSheet(QStringLiteral("QProgressBar { border: 1px solid #e2e8f0; border-radius: 4px; text-align: center; font-weight: bold; color: white;} QProgressBar::chunk { background-color: #16a34a; }"));
    else if (pred >= 50) m_predictionGauge->setStyleSheet(QStringLiteral("QProgressBar { border: 1px solid #e2e8f0; border-radius: 4px; text-align: center; font-weight: bold; color: white;} QProgressBar::chunk { background-color: #ca8a04; }"));
    else m_predictionGauge->setStyleSheet(QStringLiteral("QProgressBar { border: 1px solid #e2e8f0; border-radius: 4px; text-align: center; font-weight: bold; color: white;} QProgressBar::chunk { background-color: #dc2626; }"));
    
    generateDynamicAiInsights(employeeId, rel, prod, fat, pred);
}

void HrFactorsWidget::generateDynamicAiInsights(int employeeId, double rel, double prod, double fat, double pred)
{
    Q_UNUSED(rel);
    QStringList insights;

    insights << QStringLiteral("<b>📈 Analyse détaillée IA :</b>");

    QSqlDatabase db = QSqlDatabase::database();
    int lates = 0;
    int overdueTasks = 0;
    QStringList overdueExamples;
    double otHoursMonth = 0.0;
    double otPayMonth = 0.0;

    if (db.isOpen()) {
        QSqlQuery q(db);
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM HR_ATTENDANCE_LOG WHERE ID_EMPLOYEE = :id AND TRIM(UPPER(STATUS)) = 'LATE' AND RECORD_DATE >= TRUNC(SYSDATE) - 7"));
        q.bindValue(QStringLiteral(":id"), employeeId);
        if (q.exec() && q.next()) lates = q.value(0).toInt();

        q.prepare(QStringLiteral("SELECT COUNT(*) FROM HR_TASKS WHERE ID_EMPLOYEE = :id AND TRIM(UPPER(STATUS)) != 'COMPLETED' AND DEADLINE < SYSDATE"));
        q.bindValue(QStringLiteral(":id"), employeeId);
        if (q.exec() && q.next()) overdueTasks = q.value(0).toInt();

        q.prepare(QStringLiteral(
            "SELECT TITLE FROM HR_TASKS "
            "WHERE ID_EMPLOYEE = :id AND TRIM(UPPER(STATUS)) != 'COMPLETED' AND DEADLINE < SYSDATE "
            "ORDER BY DEADLINE ASC"));
        q.bindValue(QStringLiteral(":id"), employeeId);
        if (q.exec()) {
            while (q.next() && overdueExamples.size() < 3) {
                overdueExamples << q.value(0).toString().trimmed();
            }
        }

        q.prepare(QStringLiteral(
            "SELECT NVL(SUM(EXTRA_HOURS), 0), NVL(SUM(TOTAL_PAYMENT), 0) FROM HR_OVERTIME "
            "WHERE ID_EMPLOYEE = :id AND TRUNC(WORK_DATE, 'MM') = TRUNC(SYSDATE, 'MM')"));
        q.bindValue(QStringLiteral(":id"), employeeId);
        if (q.exec() && q.next()) {
            otHoursMonth = q.value(0).toDouble();
            otPayMonth = q.value(1).toDouble();
        }
    }

    if (pred >= 75.0) {
        insights << QStringLiteral("- <b>Dynamique Globale :</b> 🌟 Excellente dynamique globale. Félicitez l'employé !");
    } else if (pred < 50.0) {
        insights << QStringLiteral("- <b>Dynamique Globale :</b> 📉 Performance insuffisante. Une intervention managériale est nécessaire.");
    }
    
    if (prod >= 85.0) {
        insights << QStringLiteral("- <b>Productivité :</b> Le taux d'accomplissement des tâches est exceptionnel.");
    }
    
    if (fat >= 60.0) {
        insights << QStringLiteral("- <b>Fatigue :</b> ⚠️ Critique (%1%). L'employé approche de l'épuisement professionnel. Recommandez un congé immédiat.").arg(QString::number(fat, 'f', 1));
    } else if (fat >= 40.0) {
        insights << QStringLiteral("- <b>Fatigue :</b> ⚠️ Modérée (%1%). Pensez à alléger la charge de travail.").arg(QString::number(fat, 'f', 1));
    }

    if (otHoursMonth > 40.0) {
        insights << QStringLiteral(
                     "- <b>Heures supplémentaires :</b> ⚠️ Cet employé dépasse <b>40</b> h d’HS ce mois "
                     "(%1 h, soit ~%2 DT). Risque fatigue élevé — envisager une répartition ou du repos.")
                     .arg(QString::number(otHoursMonth, 'f', 1))
                     .arg(QString::number(otPayMonth, 'f', 2));
    } else if (otHoursMonth > 25.0) {
        insights << QStringLiteral(
                     "- <b>Heures supplémentaires :</b> Charge HS soutenue (%1 h ce mois, ~%2 DT). Surveiller la charge.")
                     .arg(QString::number(otHoursMonth, 'f', 1))
                     .arg(QString::number(otPayMonth, 'f', 2));
    } else if (otHoursMonth > 0.0) {
        insights << QStringLiteral(
                     "- <b>Heures supplémentaires :</b> %1 h ce mois (~%2 DT), dans une zone maîtrisée.")
                     .arg(QString::number(otHoursMonth, 'f', 1))
                     .arg(QString::number(otPayMonth, 'f', 2));
    }
    
    if (overdueTasks > 0) {
        const QString sample = overdueExamples.isEmpty()
            ? QString()
            : QStringLiteral(" (ex: %1)").arg(overdueExamples.join(QStringLiteral(", ")));
        insights << QStringLiteral("- <b>Tâches critiques :</b> ❌ %1 tâche(s) en retard%2. Recommandation : replanifier la semaine et prioriser les urgences.")
                        .arg(overdueTasks)
                        .arg(sample);
    }
    
    if (lates > 0) {
        insights << QStringLiteral("- <b>Assiduité récente :</b> ⏰ %1 retard(s) cette semaine. Recommandation : ajuster l'horaire d'arrivée et faire un suivi RH rapide.").arg(lates);
    }
    
    bool hasBullet = false;
    for (const QString &s : std::as_const(insights)) {
        if (s.startsWith(QStringLiteral("- "))) {
            hasBullet = true;
            break;
        }
    }
    if (!hasBullet)
        insights << QStringLiteral("- ✅ Aucun problème majeur détecté. Continuez sur cette lancée.");
    
    m_aiInsightsLog->setHtml(insights.join(QStringLiteral("<br>")));
}
