#ifndef DIALOGAJOUTCITERNE_H
#define DIALOGAJOUTCITERNE_H

#include <QDialog>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QLabel>

class DialogAjoutCiterne : public QDialog
{
    Q_OBJECT
public:
    explicit DialogAjoutCiterne(QWidget *parent = nullptr);

    double  capacite() const;
    QString marque()   const;
    QString modele()   const;

private:
    void validerChamp(QLineEdit *edit, QLabel *errLabel, const QString &valeur);

    QDoubleSpinBox *m_capacite    = nullptr;
    QLineEdit      *m_marque      = nullptr;
    QLineEdit      *m_modele      = nullptr;
    QLabel         *m_errMarque   = nullptr;
    QLabel         *m_errModele   = nullptr;
    QLabel         *m_errCapacite = nullptr;
};

#endif // DIALOGAJOUTCITERNE_H
