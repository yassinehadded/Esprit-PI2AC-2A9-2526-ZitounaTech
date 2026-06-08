#ifndef SANCTIONSREWARDSWIDGET_H
#define SANCTIONSREWARDSWIDGET_H

#include <QWidget>

class QComboBox;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QPlainTextEdit;
class QLabel;
class QFrame;
class QChartView;
class QChart;

class SanctionsRewardsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SanctionsRewardsWidget(QWidget *parent = nullptr);

private slots:
    void reloadAll();
    void onAddSanction();
    void onAddReward();
    void onExportPdf();
    void onExportCsv();

private:
    void buildUi();
    void detectDb();
    void loadSanctionsTable();
    void loadRewardsTable();
    void updateKpiCards();
    void rebuildMiniChart();
    void refreshAiPanel();
    QFrame *makeKpiCard(const QString &title, QLabel **valueOut);

    QLabel *m_kpiSanctions = nullptr;
    QLabel *m_kpiRewards = nullptr;
    QLabel *m_kpiDisciplined = nullptr;
    QLabel *m_kpiRisk = nullptr;
    QLabel *m_kpiMonthly = nullptr;
    QTableWidget *m_sanctionTable = nullptr;
    QTableWidget *m_rewardTable = nullptr;
    QPlainTextEdit *m_aiText = nullptr;
    QLineEdit *m_filterEdit = nullptr;
    QComboBox *m_severityFilter = nullptr;
    QLabel *m_banner = nullptr;
    QLabel *m_loadError = nullptr;
    QChart *m_chart = nullptr;
    QChartView *m_chartView = nullptr;
    bool m_dbOk = false;
    /** True when the connection speaks Oracle SQL (OCI, or ODBC to Oracle — not only driver name "OCI"). */
    bool m_oracleDialect = false;
};

#endif
