#ifndef OVERTIMEWIDGET_H
#define OVERTIMEWIDGET_H

#include <QWidget>

#include <QtCharts/QChartView>

class QComboBox;
class QDateEdit;
class QCalendarWidget;
class QDoubleSpinBox;
class QLineEdit;
class QPushButton;
class QTableView;
class QStandardItemModel;
class QSortFilterProxyModel;
class QLabel;
class QTextEdit;
class QFrame;
class QGraphicsOpacityEffect;
class QPropertyAnimation;
class OvertimeWidget : public QWidget
{
    Q_OBJECT

public:
    explicit OvertimeWidget(QWidget *parent = nullptr);

signals:
    /// Émis après une lecture réussie depuis HR_OVERTIME ou une modification (ajout/suppression).
    void overtimeDatabaseChanged();

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void reloadFromDatabase();
    void onAddClicked();
    void onDeleteClicked();
    void applyFilters();
    void updateLivePaymentPreview();
    void refreshDerivedUi();
    void onCalendarSelectionChanged();
    void onPeriodModeChanged(int index);

private:
    void loadEmployeesIntoCombos();
    void buildUi();
    void rebuildCharts();
    void rebuildTrendChart();
    void updateKpiCards();
    void runSmartAlerts();
    void syncTableHeightToContents();

    QComboBox *m_employeeCombo = nullptr;
    QDateEdit *m_workDateEdit = nullptr;
    QCalendarWidget *m_calendar = nullptr;
    QDoubleSpinBox *m_hoursSpin = nullptr;
    QLineEdit *m_notesEdit = nullptr;
    QLabel *m_livePaymentLabel = nullptr;
    QLabel *m_confirmToast = nullptr;
    QGraphicsOpacityEffect *m_toastOpacity = nullptr;
    QPropertyAnimation *m_toastAnim = nullptr;

    QComboBox *m_filterPeriodCombo = nullptr;
    QDateEdit *m_filterAnchorDate = nullptr;
    QDateEdit *m_filterFromDate = nullptr;
    QDateEdit *m_filterToDate = nullptr;
    QComboBox *m_filterEmployeeCombo = nullptr;
    QLineEdit *m_searchEdit = nullptr;

    QTableView *m_table = nullptr;
    QStandardItemModel *m_model = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;

    QLabel *m_kpiCost = nullptr;
    QLabel *m_kpiHours = nullptr;
    QLabel *m_kpiAvgHours = nullptr;
    QLabel *m_kpiRows = nullptr;

    QTextEdit *m_insightsEdit = nullptr;
    QChartView *m_barChartView = nullptr;
    QChartView *m_trendChartView = nullptr;

    QPushButton *m_addBtn = nullptr;
    QPushButton *m_deleteBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;

    bool m_tableConfigured = false;
};

#endif // OVERTIMEWIDGET_H
