#include "dialogajoutciterne.h"
#include <QFormLayout>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QPushButton>

static const QString FIELD_OK =
    "border:1px solid #ced4da;border-radius:6px;padding:7px 10px;font-size:13px;background:#fff;";
static const QString FIELD_ERR =
    "border:2px solid #e53935;border-radius:6px;padding:7px 10px;font-size:13px;background:#fff3f3;";
static const QString ERR_LABEL =
    "color:#e53935;font-size:11px;margin-top:2px;";

DialogAjoutCiterne::DialogAjoutCiterne(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Ajouter une Citerne");
    setMinimumWidth(400);
    setModal(true);

    QVBoxLayout *mainLay = new QVBoxLayout(this);
    mainLay->setSpacing(14);
    mainLay->setContentsMargins(22, 22, 22, 22);

    // Titre
    QLabel *titre = new QLabel("Nouvelle Citerne d'Huile d'Olive");
    titre->setStyleSheet("font-size:15px;font-weight:bold;color:#2E7D32;");
    mainLay->addWidget(titre);

    // Info
    QLabel *info = new QLabel("Le numero et la date seront generes automatiquement.");
    info->setStyleSheet("font-size:12px;color:#555;background:#f0f8f0;"
                        "border-radius:6px;padding:7px;");
    mainLay->addWidget(info);

    // ── Capacite ────────────────────────────────────────
    QLabel *lblCap = new QLabel("Capacite totale * :");
    lblCap->setStyleSheet("font-weight:bold;");
    m_capacite = new QDoubleSpinBox;
    m_capacite->setRange(1, 1000000);
    m_capacite->setValue(1000);
    m_capacite->setSuffix(" L");
    m_capacite->setDecimals(0);
    m_capacite->setStyleSheet(FIELD_OK);
    m_errCapacite = new QLabel;
    m_errCapacite->setStyleSheet(ERR_LABEL);
    m_errCapacite->hide();

    // ── Marque ──────────────────────────────────────────
    QLabel *lblMarq = new QLabel("Marque * :");
    lblMarq->setStyleSheet("font-weight:bold;");
    m_marque = new QLineEdit;
    m_marque->setPlaceholderText("Ex: Inox Pro, Altech...  (obligatoire)");
    m_marque->setStyleSheet(FIELD_OK);
    m_errMarque = new QLabel("La marque est obligatoire.");
    m_errMarque->setStyleSheet(ERR_LABEL);
    m_errMarque->hide();

    // ── Modele ──────────────────────────────────────────
    QLabel *lblMod = new QLabel("Modele * :");
    lblMod->setStyleSheet("font-weight:bold;");
    m_modele = new QLineEdit;
    m_modele->setPlaceholderText("Ex: CT-5000, Tank-V2...  (obligatoire)");
    m_modele->setStyleSheet(FIELD_OK);
    m_errModele = new QLabel("Le modele est obligatoire.");
    m_errModele->setStyleSheet(ERR_LABEL);
    m_errModele->hide();

    // Validation live
    auto markOk = [](QLineEdit *e, QLabel *err) {
        e->setStyleSheet(FIELD_OK);
        err->hide();
    };
    connect(m_marque, &QLineEdit::textChanged, [=](const QString &t) {
        if (!t.trimmed().isEmpty()) markOk(m_marque, m_errMarque);
    });
    connect(m_modele, &QLineEdit::textChanged, [=](const QString &t) {
        if (!t.trimmed().isEmpty()) markOk(m_modele, m_errModele);
    });

    // Layout
    QFormLayout *form = new QFormLayout;
    form->setSpacing(4);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto addRow = [&](QLabel *lbl, QWidget *field, QLabel *err) {
        form->addRow(lbl, field);
        QLabel *spacer = new QLabel;
        spacer->setFixedHeight(2);
        form->addRow(new QLabel, err);
    };

    addRow(lblCap,  m_capacite, m_errCapacite);
    addRow(lblMarq, m_marque,   m_errMarque);
    addRow(lblMod,  m_modele,   m_errModele);
    mainLay->addLayout(form);

    // Légende champs obligatoires
    QLabel *legend = new QLabel("* Champs obligatoires");
    legend->setStyleSheet("font-size:11px;color:#888;");
    mainLay->addWidget(legend);

    // Boutons
    QDialogButtonBox *bb = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText("Enregistrer");
    bb->button(QDialogButtonBox::Ok)->setStyleSheet(
        "QPushButton{background:#2E7D32;color:white;border-radius:6px;"
        "padding:8px 22px;font-weight:bold;font-size:13px;}"
        "QPushButton:hover{background:#1B5E20;}");
    bb->button(QDialogButtonBox::Cancel)->setText("Annuler");
    bb->button(QDialogButtonBox::Cancel)->setStyleSheet(
        "QPushButton{border:1px solid #ccc;border-radius:6px;padding:8px 16px;}");

    connect(bb, &QDialogButtonBox::accepted, [this]() {
        bool ok = true;

        if (m_capacite->value() < 1) {
            m_capacite->setStyleSheet(FIELD_ERR);
            m_errCapacite->setText("La capacite doit etre superieure a 0.");
            m_errCapacite->show();
            ok = false;
        }
        if (m_marque->text().trimmed().isEmpty()) {
            m_marque->setStyleSheet(FIELD_ERR);
            m_errMarque->show();
            ok = false;
        }
        if (m_modele->text().trimmed().isEmpty()) {
            m_modele->setStyleSheet(FIELD_ERR);
            m_errModele->show();
            ok = false;
        }
        if (ok) accept();
    });
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLay->addWidget(bb);

    // Force thème clair — neutralise le dark theme global du projet
    setStyleSheet(
        "QDialog { background:#fafafa; color:#212529; }"
        "QLabel  { color:#212529; background:transparent; }"
        "QLineEdit { color:#212529; background:#ffffff; border:1px solid #ced4da; border-radius:6px; padding:7px 10px; font-size:13px; }"
        "QDoubleSpinBox { color:#212529; background:#ffffff; border:1px solid #ced4da; border-radius:6px; padding:7px 10px; font-size:13px; }"
        "QComboBox { color:#212529; background:#ffffff; border:1px solid #ced4da; border-radius:6px; padding:5px 10px; font-size:13px; }"
        "QPushButton { color:#212529; }"
        );
}

double  DialogAjoutCiterne::capacite() const { return m_capacite->value(); }
QString DialogAjoutCiterne::marque()   const { return m_marque->text().trimmed(); }
QString DialogAjoutCiterne::modele()   const { return m_modele->text().trimmed(); }
