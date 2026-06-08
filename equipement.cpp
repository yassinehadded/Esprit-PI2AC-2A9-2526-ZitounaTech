#include "equipement.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QDebug>

Equipement::Equipement(const QString &reference,
                       const QString &modele,
                       const QString &marque,
                       const QString &typeEqui,
                       const QString &etat,
                       const QString &numeroSerie,
                       double cout,
                       const QDate &dateAjout)
    : m_reference(reference)
    , m_modele(modele)
    , m_marque(marque)
    , m_typeEqui(typeEqui)
    , m_etat(etat)
    , m_numeroSerie(numeroSerie)
    , m_cout(cout)
    , m_dateAjout(dateAjout)
{
}

bool Equipement::ajouter()
{
    // Étape 1 : générer le prochain ID_EQUIPEMENT
    QSqlQuery seqQuery;
    if (!seqQuery.exec("SELECT NVL(MAX(ID), 0) + 1 FROM EQUIPEMENT")) {
        qDebug() << "Erreur récupération ID:" << seqQuery.lastError().text();
        return false;
    }
    int nextId = 1;
    if (seqQuery.next())
        nextId = seqQuery.value(0).toInt();

    // Étape 2 : insérer avec les vrais noms de colonnes Oracle
    QSqlQuery query;
    query.prepare(
        "INSERT INTO EQUIPEMENT "
        "(ID, REFERENCE, MODELE, MARQUE, TYPE_EQUI, ETAT, NUMERO_SERIE, COUT, DATE_AJOUT) "
        "VALUES (:id, :ref, :modele, :marque, :type_e, :etat, :nserie, :cout, :daj)");

    query.bindValue(":id",     nextId);
    query.bindValue(":ref",    m_reference);
    query.bindValue(":modele", m_modele);
    query.bindValue(":marque", m_marque);
    query.bindValue(":type_e", m_typeEqui);
    query.bindValue(":etat",   m_etat);
    query.bindValue(":nserie", m_numeroSerie);
    query.bindValue(":cout",   m_cout);
    query.bindValue(":daj",    m_dateAjout);

    bool ok = query.exec();
    if (!ok)
        qDebug() << "Erreur INSERT EQUIPEMENT:" << query.lastError().text();
    return ok;
}

bool Equipement::supprimer(int id)
{
    QSqlQuery query;
    query.prepare("DELETE FROM EQUIPEMENT WHERE ID = :id");
    query.bindValue(":id", id);

    bool ok = query.exec();
    if (!ok)
        qDebug() << "Erreur DELETE EQUIPEMENT:" << query.lastError().text();
    return ok;
}

bool Equipement::modifier(int id)
{
    QSqlQuery query;
    query.prepare(
        "UPDATE EQUIPEMENT SET "
        "REFERENCE=:ref, MODELE=:modele, MARQUE=:marque, TYPE_EQUI=:type_e, "
        "ETAT=:etat, NUMERO_SERIE=:nserie, COUT=:cout, DATE_AJOUT=:daj "
        "WHERE ID=:id");

    query.bindValue(":ref",    m_reference);
    query.bindValue(":modele", m_modele);
    query.bindValue(":marque", m_marque);
    query.bindValue(":type_e", m_typeEqui);
    query.bindValue(":etat",   m_etat);
    query.bindValue(":nserie", m_numeroSerie);
    query.bindValue(":cout",   m_cout);
    query.bindValue(":daj",    m_dateAjout);
    query.bindValue(":id",     id);

    bool ok = query.exec();
    if (!ok)
        qDebug() << "Erreur UPDATE EQUIPEMENT:" << query.lastError().text();
    return ok;
}
