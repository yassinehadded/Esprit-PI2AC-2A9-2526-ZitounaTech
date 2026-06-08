#ifndef FIDELITESCORE_H
#define FIDELITESCORE_H

#include <QString>

struct FideliteScore {
    int     clientId = 0;
    QString nom;
    QString prenom;

    int     totalCommandes = 0;
    double  totalKg = 0.0;
    int     joursDepuisInscription = 0;
    int     joursDepuisDerniereCommande = 0;
    double  moyenneKgParCommande = 0.0;
    int     commandesCeMois = 0;
    int     commandesCetteAnnee = 0;

    int     scoreTotal = 0;
    int     scoreFrequence = 0;
    int     scoreQuantite = 0;
    int     scoreAnciennete = 0;
    int     scoreRecence = 0;

    QString badge;
    QString couleurBadge;

    QString commentaireIA;
    bool    iaLoaded = false;
    bool    alerteInactivite = false;
};

#endif // FIDELITESCORE_H
