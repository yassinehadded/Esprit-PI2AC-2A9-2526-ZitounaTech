#include "overtimewidget.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QComboBox>
#include <QDateEdit>
#include <QCalendarWidget>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QStandardItemModel>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <QHeaderView>
#include <QFrame>
#include <QSplitter>
#include <QScrollArea>
#include <QTextEdit>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QShowEvent>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QMessageBox>
#include <QTimer>
#include <QEasingCurve>
#include <QPainter>
#include <QPen>
#include <QAbstractItemView>
#include <QSizePolicy>
#include <QBrush>
#include <QPalette>
#include <algorithm>
#include <cmath>

#include <QChart>
#include <QChartView>
#include <QBarSeries>
#include <QBarSet>
#include <QBarCategoryAxis>
#include <QValueAxis>
#include <QLineSeries>
#include <QLegend>

namespace {

constexpr double kDefaultHourlyBonus = 15.0;
constexpr double kFatigueHoursThreshold = 40.0;

static QDate weekStartMonday(const QDate &d)
{
    if (!d.isValid())
        return {};
    return d.addDays(1 - d.dayOfWeek());
}

static QDate weekEndSunday(const QDate &d)
{
    const QDate s = weekStartMonday(d);
    return s.isValid() ? s.addDays(6) : QDate();
}

class MoneyBadgeDelegate : public QStyledItemDelegate
{
public:
    explicit MoneyBadgeDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        option->backgroundBrush = QColor(QStringLiteral("#ECFDF5"));
        option->palette.setColor(QPalette::Text, QColor(QStringLiteral("#047857")));
        option->font.setBold(true);
    }
};

class OvertimeFilterProxyModel : public QSortFilterProxyModel
{
public:
    explicit OvertimeFilterProxyModel(QObject *parent = nullptr)
        : QSortFilterProxyModel(parent)
    {}

    enum PeriodMode { AllPeriods, OneDay, OneWeek, OneMonth, CustomRange };

    PeriodMode periodMode = AllPeriods;
    QDate anchorDate;
    QDate rangeFrom;
    QDate rangeTo;
    int filterEmployeeId = -1;
    QString searchText;

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override
    {
        const QAbstractItemModel *m = sourceModel();
        if (!m)
            return false;

        const int empId = m->index(sourceRow, 1, sourceParent).data().toInt();
        if (filterEmployeeId > 0 && empId != filterEmployeeId)
            return false;

        const QDate workDate = m->index(sourceRow, 3, sourceParent).data(Qt::UserRole).toDate();
        if (!workDate.isValid())
            return false;

        switch (periodMode) {
        case AllPeriods:
            break;
        case OneDay:
            if (!anchorDate.isValid() || workDate != anchorDate)
                return false;
            break;
        case OneWeek: {
            const QDate ws = weekStartMonday(anchorDate);
            const QDate we = weekEndSunday(anchorDate);
            if (!ws.isValid() || workDate < ws || workDate > we)
                return false;
            break;
        }
        case OneMonth:
            if (!anchorDate.isValid()
                || workDate.year() != anchorDate.year()
                || workDate.month() != anchorDate.month()) {
                return false;
            }
            break;
        case CustomRange:
            if (rangeFrom.isValid() && workDate < rangeFrom)
                return false;
            if (rangeTo.isValid() && workDate > rangeTo)
                return false;
            break;
        }

        const QString needle = searchText.trimmed();
        if (!needle.isEmpty()) {
            const QString name = m->index(sourceRow, 2, sourceParent).data().toString();
            const QString notes = m->index(sourceRow, 8, sourceParent).data().toString();
            if (!name.contains(needle, Qt::CaseInsensitive) && !notes.contains(needle, Qt::CaseInsensitive))
                return false;
        }

        return true;
    }

    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override
    {
        const int col = sortColumn();
        const QAbstractItemModel *m = sourceModel();
        if (!m)
            return QSortFilterProxyModel::lessThan(left, right);

        if (col == 3) {
            const QDate dl = m->data(left, Qt::UserRole).toDate();
            const QDate dr = m->data(right, Qt::UserRole).toDate();
            return dl < dr;
        }
        if (col == 4 || col == 6 || col == 7) {
            const double vl = m->data(left, Qt::UserRole + 1).toDouble();
            const double vr = m->data(right, Qt::UserRole + 1).toDouble();
            return vl < vr;
        }

        return QSortFilterProxyModel::lessThan(left, right);
    }
};

} // namespace

OvertimeWidget::OvertimeWidget(QWidget *parent)
    : QWidget(parent)
{
    buildUi();

    m_toastOpacity = new QGraphicsOpacityEffect(m_confirmToast);
    m_confirmToast->setGraphicsEffect(m_toastOpacity);
    m_toastOpacity->setOpacity(0.0);

    m_toastAnim = new QPropertyAnimation(m_toastOpacity, "opacity", this);
    m_toastAnim->setDuration(450);
    m_toastAnim->setEasingCurve(QEasingCurve::OutCubic);

    connect(m_hoursSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &OvertimeWidget::updateLivePaymentPreview);
    connect(m_filterPeriodCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &OvertimeWidget::onPeriodModeChanged);
    connect(m_filterAnchorDate, &QDateEdit::dateChanged, this, &OvertimeWidget::applyFilters);
    connect(m_filterFromDate, &QDateEdit::dateChanged, this, &OvertimeWidget::applyFilters);
    connect(m_filterToDate, &QDateEdit::dateChanged, this, &OvertimeWidget::applyFilters);
    connect(m_filterEmployeeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &OvertimeWidget::applyFilters);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &OvertimeWidget::applyFilters);
    connect(m_calendar, &QCalendarWidget::selectionChanged, this, &OvertimeWidget::onCalendarSelectionChanged);
    connect(m_workDateEdit, &QDateEdit::dateChanged, this, [this](const QDate &d) {
        if (m_calendar && d.isValid())
            m_calendar->setSelectedDate(d);
        updateLivePaymentPreview();
    });

    connect(m_refreshBtn, &QPushButton::clicked, this, &OvertimeWidget::reloadFromDatabase);
    connect(m_addBtn, &QPushButton::clicked, this, &OvertimeWidget::onAddClicked);
    connect(m_deleteBtn, &QPushButton::clicked, this, &OvertimeWidget::onDeleteClicked);

    updateLivePaymentPreview();
    onPeriodModeChanged(m_filterPeriodCombo->currentIndex());
}

void OvertimeWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!m_tableConfigured) {
        m_tableConfigured = true;
        reloadFromDatabase();
    }
}

void OvertimeWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setSpacing(14);

    auto *title = new QLabel(tr("<b style='font-size:18px;color:#0f172a;'>Heures supplémentaires & paie</b>"), this);
    title->setTextFormat(Qt::RichText);
    root->addWidget(title);

    auto *splitter = new QSplitter(Qt::Horizontal, this);

    // ----- Left: calendar + form -----
    auto *leftPane = new QWidget(splitter);
    auto *leftLay = new QVBoxLayout(leftPane);

    m_calendar = new QCalendarWidget(leftPane);
    m_calendar->setGridVisible(true);
    m_calendar->setVerticalHeaderFormat(QCalendarWidget::ISOWeekNumbers);
    m_calendar->setStyleSheet(QStringLiteral(
        "QCalendarWidget{background:#fff;border:1px solid #e2e8f0;border-radius:12px;}"
        "QCalendarWidget QAbstractItemView:enabled{font-weight:500;color:#0f172a;}"));

    m_workDateEdit = new QDateEdit(QDate::currentDate(), leftPane);
    m_workDateEdit->setCalendarPopup(true);

    auto *formGrp = new QGroupBox(tr("Nouvelle déclaration"), leftPane);
    formGrp->setStyleSheet(QStringLiteral(
        "QGroupBox{font-weight:bold;border:1px solid #e2e8f0;border-radius:12px;margin-top:12px;padding-top:12px;background:#fafafa;}"
        "QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 6px;color:#334155;}"));

    auto *formLay = new QFormLayout(formGrp);
    m_employeeCombo = new QComboBox(formGrp);
    m_hoursSpin = new QDoubleSpinBox(formGrp);
    m_hoursSpin->setRange(0.25, 48.0);
    m_hoursSpin->setSingleStep(0.25);
    m_hoursSpin->setDecimals(2);
    m_hoursSpin->setValue(1.0);
    m_notesEdit = new QLineEdit(formGrp);
    m_notesEdit->setPlaceholderText(tr("Commentaire optionnel"));
    m_livePaymentLabel = new QLabel(formGrp);
    m_livePaymentLabel->setStyleSheet(QStringLiteral(
        "QLabel{background:#eff6ff;color:#1d4ed8;border:1px solid #bfdbfe;border-radius:10px;padding:10px 12px;font-weight:bold;}"));

    formLay->addRow(tr("Employé"), m_employeeCombo);
    formLay->addRow(tr("Date de travail"), m_workDateEdit);
    formLay->addRow(tr("Heures sup."), m_hoursSpin);
    formLay->addRow(tr("Notes"), m_notesEdit);
    formLay->addRow(tr("Montant estimé"), m_livePaymentLabel);

    m_addBtn = new QPushButton(tr("Enregistrer"), formGrp);
    m_addBtn->setCursor(Qt::PointingHandCursor);
    m_addBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:#2563eb;color:white;border:none;border-radius:10px;padding:10px 16px;font-weight:bold;}"
        "QPushButton:hover{background:#1d4ed8;} QPushButton:pressed{background:#1e40af;}"));

    m_confirmToast = new QLabel(QString(), formGrp);
    m_confirmToast->setStyleSheet(QStringLiteral(
        "QLabel{color:#166534;font-weight:bold;padding:4px;}"));
    formLay->addRow(m_addBtn);
    formLay->addRow(m_confirmToast);

    leftLay->addWidget(m_calendar);
    leftLay->addWidget(formGrp);

    // ----- Right: KPI + charts + filters + table -----
    auto *rightScroll = new QScrollArea(splitter);
    rightScroll->setWidgetResizable(true);
    auto *rightHost = new QWidget();
    rightScroll->setWidget(rightHost);
    auto *rightLay = new QVBoxLayout(rightHost);

    auto kpiRow = new QHBoxLayout();
    auto makeKpi = [this](const QString &title, QLabel *&out) {
        auto *card = new QFrame(this);
        card->setStyleSheet(QStringLiteral(
            "QFrame{background:#ffffff;border:1px solid #e2e8f0;border-radius:14px;padding:12px;}"));
        auto *vl = new QVBoxLayout(card);
        auto *tl = new QLabel(title, card);
        tl->setStyleSheet(QStringLiteral("color:#64748b;font-size:11px;font-weight:bold;text-transform:uppercase;"));
        out = new QLabel(QStringLiteral("—"), card);
        out->setStyleSheet(QStringLiteral("font-size:22px;font-weight:bold;color:#0f172a;"));
        vl->addWidget(tl);
        vl->addWidget(out);
        return card;
    };
    kpiRow->addWidget(makeKpi(tr("Coût HS (vue filtrée)"), m_kpiCost));
    kpiRow->addWidget(makeKpi(tr("Heures HS cumulées"), m_kpiHours));
    kpiRow->addWidget(makeKpi(tr("Moyenne h / fiche"), m_kpiAvgHours));
    kpiRow->addWidget(makeKpi(tr("Lignes affichées"), m_kpiRows));
    rightLay->addLayout(kpiRow);

    m_barChartView = new QChartView();
    m_barChartView->setRenderHint(QPainter::Antialiasing);
    m_barChartView->setMinimumHeight(220);
    m_barChartView->setStyleSheet(QStringLiteral("background:transparent;border:none;"));
    rightLay->addWidget(new QLabel(tr("<b>Histogramme — charge HS</b>"), this));
    rightLay->addWidget(m_barChartView);

    m_trendChartView = new QChartView();
    m_trendChartView->setRenderHint(QPainter::Antialiasing);
    m_trendChartView->setMinimumHeight(200);
    m_trendChartView->setStyleSheet(QStringLiteral("background:transparent;border:none;"));
    rightLay->addWidget(new QLabel(tr("<b>Courbe — coût mensuel global</b>"), this));
    rightLay->addWidget(m_trendChartView);

    m_insightsEdit = new QTextEdit();
    m_insightsEdit->setReadOnly(true);
    m_insightsEdit->setMaximumHeight(160);
    m_insightsEdit->setStyleSheet(QStringLiteral(
        "QTextEdit{background:#fffbeb;border:1px solid #fcd34d;border-radius:12px;padding:10px;color:#92400e;}"));
    rightLay->addWidget(new QLabel(tr("<b>Automatisation RH</b>"), this));
    rightLay->addWidget(m_insightsEdit);

    auto *filtGrp = new QGroupBox(tr("Filtres avancés"), rightHost);
    filtGrp->setStyleSheet(formGrp->styleSheet());
    auto *filtLay = new QGridLayout(filtGrp);
    m_filterPeriodCombo = new QComboBox(filtGrp);
    m_filterPeriodCombo->addItem(tr("Toutes les périodes"), OvertimeFilterProxyModel::AllPeriods);
    m_filterPeriodCombo->addItem(tr("Un jour"), OvertimeFilterProxyModel::OneDay);
    m_filterPeriodCombo->addItem(tr("Une semaine (lun–dim)"), OvertimeFilterProxyModel::OneWeek);
    m_filterPeriodCombo->addItem(tr("Un mois"), OvertimeFilterProxyModel::OneMonth);
    m_filterPeriodCombo->addItem(tr("Intervalle personnalisé"), OvertimeFilterProxyModel::CustomRange);

    m_filterAnchorDate = new QDateEdit(QDate::currentDate(), filtGrp);
    m_filterAnchorDate->setCalendarPopup(true);
    m_filterFromDate = new QDateEdit(QDate::currentDate().addDays(-7), filtGrp);
    m_filterFromDate->setCalendarPopup(true);
    m_filterToDate = new QDateEdit(QDate::currentDate(), filtGrp);
    m_filterToDate->setCalendarPopup(true);
    m_filterEmployeeCombo = new QComboBox(filtGrp);
    m_searchEdit = new QLineEdit(filtGrp);
    m_searchEdit->setPlaceholderText(tr("Recherche employé ou notes…"));

    filtLay->addWidget(new QLabel(tr("Période")), 0, 0);
    filtLay->addWidget(m_filterPeriodCombo, 0, 1);
    filtLay->addWidget(new QLabel(tr("Date pivot")), 0, 2);
    filtLay->addWidget(m_filterAnchorDate, 0, 3);
    filtLay->addWidget(new QLabel(tr("Du")), 1, 0);
    filtLay->addWidget(m_filterFromDate, 1, 1);
    filtLay->addWidget(new QLabel(tr("Au")), 1, 2);
    filtLay->addWidget(m_filterToDate, 1, 3);
    filtLay->addWidget(new QLabel(tr("Employé")), 2, 0);
    filtLay->addWidget(m_filterEmployeeCombo, 2, 1);
    filtLay->addWidget(new QLabel(tr("Recherche")), 2, 2);
    filtLay->addWidget(m_searchEdit, 2, 3);
    rightLay->addWidget(filtGrp);

    m_model = new QStandardItemModel(this);
    m_model->setColumnCount(9);
    m_model->setHorizontalHeaderLabels({
        QStringLiteral("ID"),
        QStringLiteral("IDE"),
        tr("Employé"),
        tr("Date"),
        tr("Heures sup."),
        tr("Tarif/h"),
        tr("Paiement ligne"),
        tr("Salaire total (mois)"),
        tr("Notes"),
    });

    m_proxy = new OvertimeFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setDynamicSortFilter(true);

    m_table = new QTableView(rightHost);
    m_table->setModel(m_proxy);
    m_table->setSortingEnabled(true);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_table->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    m_table->setWordWrap(false);
    m_table->setStyleSheet(QStringLiteral(
        "QTableView{background:#ffffff;border:1px solid #e2e8f0;border-radius:12px;gridline-color:#f1f5f9;}"
        "QTableView::item{padding:6px;}"
        "QTableView::item:hover{background:#f8fafc;}"));
    m_table->setColumnHidden(0, true);
    m_table->setColumnHidden(1, true);
    m_table->setItemDelegateForColumn(6, new MoneyBadgeDelegate(this));
    m_table->setItemDelegateForColumn(7, new MoneyBadgeDelegate(this));

    auto *tableActions = new QHBoxLayout();
    m_refreshBtn = new QPushButton(tr("Actualiser"));
    m_deleteBtn = new QPushButton(tr("Supprimer la ligne"));
    m_refreshBtn->setCursor(Qt::PointingHandCursor);
    m_deleteBtn->setCursor(Qt::PointingHandCursor);
    m_deleteBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:#fef2f2;color:#b91c1c;border:1px solid #fecaca;border-radius:8px;padding:8px 12px;font-weight:bold;}"));
    tableActions->addWidget(m_refreshBtn);
    tableActions->addStretch();
    tableActions->addWidget(m_deleteBtn);

    rightLay->addLayout(tableActions);
    rightLay->addWidget(m_table, 0);

    splitter->addWidget(leftPane);
    splitter->addWidget(rightScroll);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);
}

void OvertimeWidget::onPeriodModeChanged(int index)
{
    Q_UNUSED(index);
    const int mode = m_filterPeriodCombo->currentData().toInt();
    const bool custom = (mode == OvertimeFilterProxyModel::CustomRange);
    m_filterAnchorDate->setEnabled(!custom && mode != OvertimeFilterProxyModel::AllPeriods);
    m_filterFromDate->setEnabled(custom);
    m_filterToDate->setEnabled(custom);
    applyFilters();
}

void OvertimeWidget::onCalendarSelectionChanged()
{
    const QDate d = m_calendar->selectedDate();
    if (d.isValid())
        m_workDateEdit->setDate(d);
}

void OvertimeWidget::loadEmployeesIntoCombos()
{
    m_employeeCombo->clear();
    m_filterEmployeeCombo->clear();
    m_filterEmployeeCombo->addItem(tr("Tous les employés"), -1);

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen())
        return;

    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT ID, NOM, DEPART FROM EMPLOYEE ORDER BY NOM"))) {
        return;
    }
    while (q.next()) {
        const int id = q.value(0).toInt();
        const QString label = q.value(1).toString() + QStringLiteral(" (") + q.value(2).toString() + QStringLiteral(")");
        m_employeeCombo->addItem(label, id);
        m_filterEmployeeCombo->addItem(label, id);
    }
}

void OvertimeWidget::reloadFromDatabase()
{
    loadEmployeesIntoCombos();

    m_model->removeRows(0, m_model->rowCount());

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        QMessageBox::warning(this, tr("Base de données"), tr("Connexion base inactive."));
        return;
    }

    QSqlQuery q(db);
    const QString sql = QStringLiteral(
        "SELECT o.ID_OVERTIME, o.ID_EMPLOYEE, e.NOM, o.WORK_DATE, o.EXTRA_HOURS, o.HOURLY_BONUS, "
        "o.TOTAL_PAYMENT, NVL(o.NOTES,''), e.SALAIRE "
        "FROM HR_OVERTIME o JOIN EMPLOYEE e ON e.ID = o.ID_EMPLOYEE "
        "ORDER BY o.WORK_DATE DESC, o.ID_OVERTIME DESC");

    if (!q.exec(sql)) {
        QMessageBox::critical(this,
                              tr("Heures sup."),
                              tr("Impossible de charger HR_OVERTIME.\nExécutez sql/hr_overtime_oracle.sql sur Oracle.\n\n") + q.lastError().text());
        return;
    }

    while (q.next()) {
        const int otId = q.value(0).toInt();
        const int empId = q.value(1).toInt();
        const QString nom = q.value(2).toString();
        const QDate wdate = q.value(3).toDate();
        const double hours = q.value(4).toDouble();
        const double rate = q.value(5).toDouble();
        const double payRow = q.value(6).toDouble();
        const QString notes = q.value(7).toString();
        const double baseSalary = q.value(8).toDouble();

        QSqlQuery qMonth(db);
        qMonth.prepare(QStringLiteral(
            "SELECT NVL(SUM(TOTAL_PAYMENT), 0) FROM HR_OVERTIME "
            "WHERE ID_EMPLOYEE = :e "
            "AND TRUNC(WORK_DATE, 'MM') = TRUNC(TO_DATE(:d, 'YYYY-MM-DD'), 'MM')"));
        qMonth.bindValue(QStringLiteral(":e"), empId);
        qMonth.bindValue(QStringLiteral(":d"), wdate.toString(QStringLiteral("yyyy-MM-dd")));
        double monthOt = 0.0;
        if (qMonth.exec() && qMonth.next())
            monthOt = qMonth.value(0).toDouble();

        const double totalMonthSalary = baseSalary + monthOt;

        QList<QStandardItem *> row;
        auto *iId = new QStandardItem(QString::number(otId));
        auto *iEmp = new QStandardItem(QString::number(empId));
        auto *iNom = new QStandardItem(nom);
        auto *iDate = new QStandardItem(wdate.toString(QStringLiteral("dd/MM/yyyy")));
        iDate->setData(wdate, Qt::UserRole);
        auto *iHours = new QStandardItem(QString::number(hours, 'f', 2));
        iHours->setData(hours, Qt::UserRole + 1);
        auto *iRate = new QStandardItem(QString::number(rate, 'f', 2) + QStringLiteral(" DT"));
        auto *iPay = new QStandardItem(QString::number(payRow, 'f', 2) + QStringLiteral(" DT"));
        iPay->setData(payRow, Qt::UserRole + 1);
        auto *iTot = new QStandardItem(QString::number(totalMonthSalary, 'f', 2) + QStringLiteral(" DT"));
        iTot->setData(totalMonthSalary, Qt::UserRole + 1);
        auto *iNotes = new QStandardItem(notes);

        row << iId << iEmp << iNom << iDate << iHours << iRate << iPay << iTot << iNotes;
        m_model->appendRow(row);
    }

    applyFilters();
    emit overtimeDatabaseChanged();
}

void OvertimeWidget::applyFilters()
{
    auto *p = static_cast<OvertimeFilterProxyModel *>(m_proxy);
    if (!p || !m_filterPeriodCombo)
        return;

    p->periodMode = static_cast<OvertimeFilterProxyModel::PeriodMode>(m_filterPeriodCombo->currentData().toInt());
    p->anchorDate = m_filterAnchorDate->date();
    p->rangeFrom = m_filterFromDate->date();
    p->rangeTo = m_filterToDate->date();
    p->filterEmployeeId = m_filterEmployeeCombo->currentData().toInt();
    p->searchText = m_searchEdit->text();
    p->invalidate();
    refreshDerivedUi();
}

void OvertimeWidget::updateLivePaymentPreview()
{
    const double h = m_hoursSpin ? m_hoursSpin->value() : 0.0;
    const double amt = h * kDefaultHourlyBonus;
    if (m_livePaymentLabel) {
        m_livePaymentLabel->setText(tr("%1 h × %2 DT/h = <b>%3 DT</b>")
                                        .arg(QString::number(h, 'f', 2))
                                        .arg(QString::number(kDefaultHourlyBonus, 'f', 0))
                                        .arg(QString::number(amt, 'f', 2)));
    }
}

void OvertimeWidget::refreshDerivedUi()
{
    updateKpiCards();
    rebuildCharts();
    rebuildTrendChart();
    QTimer::singleShot(0, this, [this]() { syncTableHeightToContents(); });
}

void OvertimeWidget::syncTableHeightToContents()
{
    if (!m_table || !m_proxy)
        return;

    m_table->resizeRowsToContents();

    const int rows = m_proxy->rowCount();
    int h = m_table->horizontalHeader()->height();
    h += m_table->contentsMargins().top() + m_table->contentsMargins().bottom();
    h += m_table->frameWidth() * 2;

    if (rows <= 0) {
        const int emptyHint = m_table->verticalHeader()->defaultSectionSize() * 2;
        h += emptyHint;
    } else {
        for (int i = 0; i < rows; ++i)
            h += m_table->rowHeight(i);
    }

    m_table->setFixedHeight(h);
}

void OvertimeWidget::updateKpiCards()
{
    if (!m_proxy || !m_kpiCost)
        return;

    double sumPay = 0.0;
    double sumHours = 0.0;
    int rows = m_proxy->rowCount();

    for (int r = 0; r < rows; ++r) {
        const QModelIndex payIx = m_proxy->index(r, 6);
        const QModelIndex hIx = m_proxy->index(r, 4);
        sumPay += payIx.data(Qt::UserRole + 1).toDouble();
        sumHours += hIx.data(Qt::UserRole + 1).toDouble();
    }

    const double avgHours = rows > 0 ? sumHours / double(rows) : 0.0;
    m_kpiCost->setText(QString::number(sumPay, 'f', 2) + QStringLiteral(" DT"));
    m_kpiHours->setText(QString::number(sumHours, 'f', 2) + QStringLiteral(" h"));
    m_kpiAvgHours->setText(QString::number(avgHours, 'f', 2) + QStringLiteral(" h"));
    m_kpiRows->setText(QString::number(rows));

    runSmartAlerts();
}

void OvertimeWidget::rebuildCharts()
{
    if (!m_barChartView || !m_proxy || !m_model)
        return;

    QMap<QString, double> hoursByName;
    const int n = m_proxy->rowCount();
    for (int r = 0; r < n; ++r) {
        const QString name = m_proxy->index(r, 2).data().toString();
        const double h = m_proxy->index(r, 4).data(Qt::UserRole + 1).toDouble();
        hoursByName[name] += h;
    }

    QList<QPair<QString, double>> pairs;
    for (auto it = hoursByName.constBegin(); it != hoursByName.constEnd(); ++it)
        pairs.append(qMakePair(it.key(), it.value()));
    std::sort(pairs.begin(), pairs.end(), [](const auto &a, const auto &b) { return a.second > b.second; });

    auto *chart = new QChart();
    chart->setTitle(tr("Top employés — heures sup. (période filtrée)"));
    chart->setTitleFont(QFont(QStringLiteral("Segoe UI"), 11, QFont::Bold));
    chart->setBackgroundRoundness(8);
    chart->setMargins(QMargins(16, 16, 16, 16));

    auto *series = new QBarSeries();
    series->setBarWidth(0.72);

    QStringList categories;
    const int topN = qMin(8, pairs.size());
    auto *barSet = new QBarSet(tr("Heures sup."));
    barSet->setBrush(QColor(QStringLiteral("#6366f1")));
    barSet->setLabelColor(QColor(QStringLiteral("#312e81")));

    if (topN == 0) {
        *barSet << 0.01;
        categories << tr("—");
    } else {
        for (int i = 0; i < topN; ++i) {
            *barSet << pairs.at(i).second;
            categories << pairs.at(i).first;
        }
    }
    series->append(barSet);
    chart->addSeries(series);

    auto *axisX = new QBarCategoryAxis();
    axisX->append(categories);
    axisX->setLabelsAngle(-28);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QValueAxis();
    axisY->setTitleText(tr("Heures"));
    axisY->setLabelFormat("%.1f");
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    chart->legend()->setAlignment(Qt::AlignBottom);
    chart->legend()->setVisible(true);
    chart->setAnimationOptions(QChart::SeriesAnimations);

    m_barChartView->setChart(chart);
}

void OvertimeWidget::rebuildTrendChart()
{
    if (!m_trendChartView)
        return;

    auto *chart = new QChart();
    chart->setTitle(tr("Somme des paiements HS — 6 derniers mois"));
    chart->setTitleFont(QFont(QStringLiteral("Segoe UI"), 11, QFont::Bold));
    chart->setBackgroundRoundness(8);

    auto *series = new QLineSeries();
    series->setName(tr("Coût (DT)"));
    series->setPen(QPen(QColor(QStringLiteral("#0ea5e9")), 3));

    QStringList cats;
    QSqlDatabase db = QSqlDatabase::database();
    if (db.isOpen()) {
        QSqlQuery q(db);
        const QString sql = QStringLiteral(
            "SELECT TO_CHAR(TRUNC(o.WORK_DATE, 'MM'), 'YYYY-MM') AS M, SUM(o.TOTAL_PAYMENT) "
            "FROM HR_OVERTIME o "
            "WHERE o.WORK_DATE >= ADD_MONTHS(TRUNC(SYSDATE, 'MM'), -5) "
            "GROUP BY TRUNC(o.WORK_DATE, 'MM') "
            "ORDER BY TRUNC(o.WORK_DATE, 'MM')");
        if (q.exec()) {
            qreal x = 0;
            while (q.next()) {
                cats << q.value(0).toString();
                series->append(x++, q.value(1).toDouble());
            }
        }
    }

    if (cats.isEmpty()) {
        cats << tr("N/A");
        series->append(0, 0);
    }

    chart->addSeries(series);

    auto *axisX = new QBarCategoryAxis();
    axisX->append(cats);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QValueAxis();
    axisY->setTitleText(tr("DT"));
    axisY->setLabelFormat("%.0f");
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    chart->legend()->setVisible(false);
    chart->setAnimationOptions(QChart::SeriesAnimations);

    m_trendChartView->setChart(chart);
}

void OvertimeWidget::runSmartAlerts()
{
    if (!m_insightsEdit)
        return;

    QStringList lines;
    lines << QStringLiteral("<b>%1</b>").arg(tr("Synthèse intelligent RH"));

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        m_insightsEdit->setHtml(lines.join(QStringLiteral("<br>")));
        return;
    }

    QSqlQuery q(db);
    const QString overloadSql = QStringLiteral(
        "SELECT e.NOM, SUM(o.EXTRA_HOURS) "
        "FROM HR_OVERTIME o JOIN EMPLOYEE e ON e.ID = o.ID_EMPLOYEE "
        "WHERE TRUNC(o.WORK_DATE, 'MM') = TRUNC(SYSDATE, 'MM') "
        "GROUP BY e.ID, e.NOM "
        "HAVING SUM(o.EXTRA_HOURS) > :lim "
        "ORDER BY SUM(o.EXTRA_HOURS) DESC");

    q.prepare(overloadSql);
    q.bindValue(QStringLiteral(":lim"), kFatigueHoursThreshold);
    if (q.exec()) {
        bool any = false;
        while (q.next()) {
            any = true;
            const QString nom = q.value(0).toString();
            const double hrs = q.value(1).toDouble();
            lines << tr("⚠️ Fatigue / surcharge : %1 cumule <b>%2</b> h d’heures sup. ce mois (seuil %3 h).")
                         .arg(nom)
                         .arg(QString::number(hrs, 'f', 1))
                         .arg(QString::number(kFatigueHoursThreshold, 'f', 0));
        }
        if (!any)
            lines << tr("✅ Aucun employé ne dépasse %1 h d’heures sup. ce mois.")
                         .arg(QString::number(kFatigueHoursThreshold, 'f', 0));
    }

    double filteredCost = 0.0;
    const int rc = m_proxy ? m_proxy->rowCount() : 0;
    for (int r = 0; r < rc; ++r)
        filteredCost += m_proxy->index(r, 6).data(Qt::UserRole + 1).toDouble();

    lines << tr("💶 Coût HS agrégé (filtre courant) : <b>%1 DT</b>.").arg(QString::number(filteredCost, 'f', 2));

    QSqlQuery q2(db);
    if (q2.exec(QStringLiteral("SELECT AVG(EXTRA_HOURS) FROM HR_OVERTIME"))) {
        if (q2.next()) {
            lines << tr("📊 Moyenne nationale des lignes HS en base : %1 h / déclaration.")
                         .arg(QString::number(q2.value(0).toDouble(), 'f', 2));
        }
    }

    m_insightsEdit->setHtml(lines.join(QStringLiteral("<br>")));
}

void OvertimeWidget::onAddClicked()
{
    const int empId = m_employeeCombo->currentData().toInt();
    const QDate d = m_workDateEdit->date();
    const double hours = m_hoursSpin->value();

    if (empId <= 0) {
        QMessageBox::warning(this, tr("Validation"), tr("Choisissez un employé."));
        return;
    }
    if (!d.isValid()) {
        QMessageBox::warning(this, tr("Validation"), tr("Date invalide."));
        return;
    }
    if (hours <= 0) {
        QMessageBox::warning(this, tr("Validation"), tr("Le nombre d’heures doit être positif."));
        return;
    }

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        QMessageBox::warning(this, tr("Base"), tr("Pas de connexion."));
        return;
    }

    QSqlQuery dup(db);
    dup.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM HR_OVERTIME WHERE ID_EMPLOYEE = :e "
        "AND TRUNC(WORK_DATE) = TRUNC(TO_DATE(:d, 'YYYY-MM-DD'))"));
    dup.bindValue(QStringLiteral(":e"), empId);
    dup.bindValue(QStringLiteral(":d"), d.toString(QStringLiteral("yyyy-MM-dd")));
    if (dup.exec() && dup.next() && dup.value(0).toInt() > 0) {
        QMessageBox::warning(this,
                               tr("Doublon"),
                               tr("Une entrée existe déjà pour cet employé à cette date. Supprimez-la ou modifiez la journée."));
        return;
    }

    QSqlQuery ins(db);
    ins.prepare(QStringLiteral(
        "INSERT INTO HR_OVERTIME (ID_EMPLOYEE, WORK_DATE, EXTRA_HOURS, HOURLY_BONUS, NOTES) "
        "VALUES (:emp, TO_DATE(:d, 'YYYY-MM-DD'), :h, :rate, :notes)"));
    ins.bindValue(QStringLiteral(":emp"), empId);
    ins.bindValue(QStringLiteral(":d"), d.toString(QStringLiteral("yyyy-MM-dd")));
    ins.bindValue(QStringLiteral(":h"), hours);
    ins.bindValue(QStringLiteral(":rate"), kDefaultHourlyBonus);
    ins.bindValue(QStringLiteral(":notes"), m_notesEdit->text());

    if (!ins.exec()) {
        QMessageBox::critical(this, tr("Erreur SQL"), ins.lastError().text());
        return;
    }

    m_confirmToast->setText(tr("✔ Enregistré — bonus ajouté au calcul du salaire mensuel."));
    m_toastAnim->stop();
    m_toastAnim->setStartValue(0.0);
    m_toastAnim->setEndValue(1.0);
    m_toastAnim->start();
    QTimer::singleShot(2200, this, [this]() {
        if (!m_toastAnim || !m_toastOpacity)
            return;
        m_toastAnim->stop();
        m_toastAnim->setStartValue(1.0);
        m_toastAnim->setEndValue(0.0);
        m_toastAnim->start();
    });

    m_notesEdit->clear();
    reloadFromDatabase();
}

void OvertimeWidget::onDeleteClicked()
{
    if (!m_table || !m_proxy || !m_model)
        return;
    QModelIndex px = m_table->currentIndex();
    if (!px.isValid()) {
        QMessageBox::information(this, tr("Suppression"), tr("Sélectionnez une ligne."));
        return;
    }
    const QModelIndex src = m_proxy->mapToSource(px);
    const int otId = m_model->item(src.row(), 0)->text().toInt();
    if (otId <= 0)
        return;

    if (QMessageBox::question(this,
                              tr("Confirmer"),
                              tr("Supprimer cette ligne d’heures supplémentaires ?"))
        != QMessageBox::Yes) {
        return;
    }

    QSqlDatabase db = QSqlDatabase::database();
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM HR_OVERTIME WHERE ID_OVERTIME = :id"));
    q.bindValue(QStringLiteral(":id"), otId);
    if (!q.exec()) {
        QMessageBox::critical(this, tr("Erreur"), q.lastError().text());
        return;
    }
    reloadFromDatabase();
}
