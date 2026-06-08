#ifndef SUIVICITERNEWIDGET_H
#define SUIVICITERNEWIDGET_H

#include <QWidget>
#include <QTableWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QDateEdit>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QSqlQuery>
#include <QTimer>
#include "suiviciterne.h"

class SuiviCiterneWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SuiviCiterneWidget(QWidget* parent = nullptr);
    void charger();

private slots:
    void onReserver();
    void onConfirmerReservation();
    void onAnnulerReservation();
    void onHistorique();
    void onArchiver();
    void onMettreEnPanne();
    void onRemettreDisponible();
    void onSelectionChanged();
    void onFiltreEtat(int idx);
    void onFiltreDate();
    void onToutAfficher();
    void onSearchChanged(const QString& text);
    void verifierDisponibiliteAutomatique();

private:
    void setupUI();
    void connecterSignaux();
    void afficherCiternes(const QList<SuiviCiterne>& liste);
    void setStatus(const QString& msg, bool erreur = false);
    int  getIdSelectionne() const;
    SuiviCiterne getCiterneSelectionnee() const;

    enum Col { COL_ID=0, COL_NOM, COL_CAP, COL_UTIL, COL_ETAT, COL_NETT, COL_COUNT };

    QTableWidget* m_table         {nullptr};
    QLineEdit*    m_searchEdit    {nullptr};
    QComboBox*    m_comboEtat     {nullptr};
    QDateEdit*    m_filterDate    {nullptr};
    QPushButton*  m_btnDispoDate  {nullptr};
    QPushButton*  m_btnTout       {nullptr};
    QLabel*       m_statusLabel   {nullptr};

    // Boutons action
    QPushButton*  m_btnReserver   {nullptr};
    QPushButton*  m_btnDisponible {nullptr};
    QPushButton*  m_btnHistorique {nullptr};
    QPushButton*  m_btnArchiver   {nullptr};
    QPushButton*  m_btnPanne      {nullptr};

    // Formulaire réservation
    QGroupBox*    m_reservGroup   {nullptr};
    QDateEdit*    m_reservDate    {nullptr};
    QLineEdit*    m_reservMotif   {nullptr};
    QPushButton*  m_btnConfirmer  {nullptr};
    QPushButton*  m_btnAnnulerRes {nullptr};

    QList<SuiviCiterne> m_citernes;
};

#endif
