#ifndef EMPLOYEE_H
#define EMPLOYEE_H

#include <QString>
#include <QSqlQuery>
#include <QDate>

class Employee
{
private:
    int id;
    QString nom, email, telephone, depart, poste, mot_de_passe;
    double salaire;
    QDate date_debut;

public:
    Employee(){}
    Employee(QString nom, QString email, QString telephone,
             QString depart, QString poste,
             double salaire, QDate date_debut,
             QString mot_de_passe);

    bool ajouter();
    /// Supprime l'employé et les données RH liées (présences, tâches, congés).
    /// Si \a errorMessage est fourni, contient le texte Oracle/ODBC en cas d'échec.
    bool supprimer(int id, QString *errorMessage = nullptr);
    bool modifier(int id);
    QSqlQuery afficher();
    static QString hashPassword(const QString &plainPassword);
    static bool hasAnyEmployee(QString *errorMessage = nullptr);
    static bool authenticate(const QString &identifier, const QString &password, QString *errorMessage = nullptr);
};

#endif

