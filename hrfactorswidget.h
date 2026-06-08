#ifndef HRFACTORSWIDGET_H
#define HRFACTORSWIDGET_H

#include <QWidget>

class QTabWidget;
class QComboBox;
class QDateEdit;
class QSpinBox;
class QPushButton;
class QLabel;
class QLineEdit;
class QTextEdit;
class QProgressBar;
class QTableView;
class QListWidget;
class QStandardItemModel;
class QSortFilterProxyModel;
class QModelIndex;
class QCheckBox;
class QCalendarWidget;
class QScrollArea;

class HrFactorsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit HrFactorsWidget(QWidget *parent = nullptr);
    ~HrFactorsWidget();

signals:
    /// HS / données RH opérationnelles mises à jour (pour rafraîchir statistiques globales).
    void operationalHrDataChanged();

private slots:
    // Attendance Actions
    void onSaveAttendanceClicked();
    void onDeleteAttendanceClicked();
    
    // Task Actions
    void onAssignTaskClicked();
    void onCompleteTaskClicked();
    void onRefreshTasksClicked();
    void onAttendanceTableDoubleClicked(const QModelIndex &index);
    void onOpenAttendanceCalendarClicked();
    void onAttendanceCalendarDateChanged();
    
    // Analytics Actions
    void onAnalyticsEmployeeChanged(int index);
    void applyAttendanceFilters();
    void applyTaskFilters();
    void renderAttendanceCalendarList();

private:
    void buildUi();
    void buildAttendanceTab(QWidget *parent);
    void buildTaskTab(QWidget *parent);
    void buildAnalyticsTab(QWidget *parent);
    
    void loadEmployees();
    void loadRecentAttendance();
    void loadPendingTasks();
    bool upsertAttendanceRecord(int employeeId, const QDate &date, const QString &status, int lateMinutes, const QString &notes);
    
    // Automatic Calculators
    void refreshDashboard(int employeeId);
    double calculateReliability(int employeeId);
    double calculateProductivity(int employeeId);
    double calculateFatigue(int employeeId);
    void generateDynamicAiInsights(int employeeId, double rel, double prod, double fat, double pred);

    // --- UI Elements ---
    QTabWidget *m_mainTabWidget = nullptr;
    QWidget *m_analyticsTabWidget = nullptr;
    
    // Shared
    QComboBox *m_attEmployeeCombo = nullptr;
    QComboBox *m_taskEmployeeCombo = nullptr;
    QComboBox *m_analyticsEmployeeCombo = nullptr;

    // View 1: Attendance
    QDateEdit *m_attDate = nullptr;
    QComboBox *m_attStatusCombo = nullptr;
    QSpinBox *m_attLateMinutes = nullptr;
    QLineEdit *m_attNotes = nullptr;
    QTableView *m_attTable = nullptr;
    QPushButton *m_deleteAttBtn = nullptr;
    QPushButton *m_openCalendarBtn = nullptr;
    QDateEdit *m_attFilterDate = nullptr;
    QCheckBox *m_attAllDatesCheck = nullptr;
    QComboBox *m_attFilterEmployee = nullptr;
    QComboBox *m_attFilterStatus = nullptr;
    QLineEdit *m_attSearchEdit = nullptr;
    QStandardItemModel *m_attModel = nullptr;
    QSortFilterProxyModel *m_attProxy = nullptr;
    QWidget *m_attManualPanel = nullptr;
    QWidget *m_attCalendarPanel = nullptr;
    QCalendarWidget *m_attCalendar = nullptr;
    QScrollArea *m_attCalendarScroll = nullptr;
    QWidget *m_attCalendarListHost = nullptr;
    QLabel *m_attCalendarToast = nullptr;
    bool m_attCalendarMode = false;
    
    // View 2: Tasks
    QLineEdit *m_taskTitle = nullptr;
    QDateEdit *m_taskDeadline = nullptr;
    QComboBox *m_taskPriority = nullptr;
    QSpinBox *m_taskDifficulty = nullptr;
    QTableView *m_taskTable = nullptr;
    QPushButton *m_completeTaskBtn = nullptr;
    QDateEdit *m_taskFilterDate = nullptr;
    QCheckBox *m_taskAllDatesCheck = nullptr;
    QComboBox *m_taskFilterStatus = nullptr;
    QComboBox *m_taskFilterEmployee = nullptr;
    QLineEdit *m_taskSearchEdit = nullptr;
    QStandardItemModel *m_taskModel = nullptr;
    QSortFilterProxyModel *m_taskProxy = nullptr;
    
    // View 3: Analytics
    QLabel *m_reliabilityLabel = nullptr;
    QLabel *m_productivityLabel = nullptr;
    QLabel *m_fatigueLabel = nullptr;
    QTextEdit *m_aiInsightsLog = nullptr;
    QProgressBar *m_predictionGauge = nullptr;
};

#endif // HRFACTORSWIDGET_H
