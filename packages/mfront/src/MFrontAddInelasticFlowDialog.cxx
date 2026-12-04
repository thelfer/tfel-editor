/*!
 * \file   MFrontAddInelasticFlowDialog.cxx
 * \brief
 * \author Thomas Helfer
 * \date   07/08/2019
 */

#include <algorithm>
#include <QtCore/QItemSelectionModel>
#include <QtWidgets/QLabel>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QListView>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QPushButton>
#include <QtCore/QStringListModel>
#include <QtWidgets/QDialogButtonBox>
#include "MFront/AbstractBehaviourDSL.hxx"
#include "MFront/BehaviourDescription.hxx"
#include "MFront/BehaviourBrick/StressCriterion.hxx"
#include "MFront/BehaviourBrick/StressCriterionFactory.hxx"
#include "MFront/BehaviourBrick/InelasticFlowFactory.hxx"
#include "MFront/BehaviourBrick/IsotropicHardeningRuleFactory.hxx"
#include "MFront/BehaviourBrick/KinematicHardeningRuleFactory.hxx"
#include "TFEL/GUI/MFrontBehaviourWizard.hxx"
#include "TFEL/GUI/MFrontAddInelasticFlowDialog.hxx"

namespace tfel::gui {

  namespace {

    //! \brief select an option of a combo box
    static void select_option(QComboBox* const c, const QString& option) {
      if (option.isEmpty()) {
        return;
      }
      const auto i = c->findText(option);
      if (i >= 0) {
        c->setCurrentIndex(i);
        return;
      }
      // the lists of the dialog are the registered bricks which are compatible
      // with the behaviour, so a description names an option such a list holds.
      // When it does not, the option is added and selected: an unknown option
      // shown as nothing selected would be dropped by the first Ok without the
      // user ever seeing that it was gone.
      c->addItem(option);
      c->setCurrentIndex(c->count() - 1);
    }  // end of select_option

    /*!
     * \brief the row the list of the selected hardening rules selects, -1 when
     * it selects none
     *
     * The button which takes a rule back and the rule it works on are read with
     * this one function, which is what keeps them naming the same rule.
     */
    static int selected_rule_row(QListView *const v) {
      auto *const sm = v->selectionModel();
      if ((sm == nullptr) || (!sm->hasSelection())) {
        return -1;
      }
      return sm->selection().first().topLeft().row();
    }  // end of selected_rule_row

    /*!
     * \brief set up one of the two lists of the selected hardening rules
     * \param[in] v: the view
     * \param[in] m: the model, which \p v borrows and the dialog owns
     */
    static void setup_selected_rules_list(QListView *const v,
                                         QStringListModel *const m) {
      // the model is set here and nowhere else: a view built without one has no
      // selection model at all and a later setModel installs a new one, so a
      // button enabled by the selection of the first would never hear that a
      // rule is selected. The dialog owns the model (issue #66).
      v->setModel(m);
      // one rule at a time is what the button below the list works on
      v->setSelectionMode(QAbstractItemView::SingleSelection);
      v->setSelectionBehavior(QAbstractItemView::SelectRows);
      // a QStringListModel hands out editable rows and the default edit
      // triggers of a view are a double click and a key press: left that way, a
      // double click on a rule opens an editor over it, and whatever is typed
      // there reaches the generated file as the name of an hardening rule the
      // registries of MFront know nothing about. The names of the rules are
      // what the combo box offers and nothing else.
      v->setEditTriggers(QAbstractItemView::NoEditTriggers);
    }  // end of setup_selected_rules_list

    /*!
     * \brief append a rule to the list of the selected ones and select it
     * \param[in] v: the view of the list
     * \param[in] m: the model of the list
     * \param[in] rule: the name to append, nothing being appended when it is
     * empty
     */
    static void append_selected_rule(QListView *const v,
                                   QStringListModel *const m,
                                   const QString &rule) {
      if (rule.isEmpty()) {
        // the empty name is a row the list shows as nothing and the file writes
        // as `isotropic_hardening: ""`
        return;
      }
      // one row is appended, not the whole list rewritten: setStringList resets
      // the model for the sake of one name. Measured on this dialog, the two
      // spellings are not told apart by any behaviour, because the selection is
      // named just below and the callers re-check the buttons themselves; the
      // cheap operation is kept because it is the cheap operation.
      const auto n = m->rowCount();
      m->insertRow(n);
      m->setData(m->index(n, 0), rule);
      // the rule which has just been added is the one the user is looking at,
      // and the one that button has to be ready to take back: it is named here
      // and not left to the model, which says nothing about the selection it
      // holds after a row is added to it.
      v->selectionModel()->setCurrentIndex(
          m->index(n, 0),
          QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }  // end of append_selected_rule

    /*!
     * \brief take the selected rule out of the list of the selected ones
     * \param[in] v: the view of the list
     * \param[in] m: the model of the list
     *
     * \note nothing is removed when the list selects nothing or names a row it
     * does not hold, which the button disabled while no rule is selected makes
     * impossible to reach
     */
    static void remove_selected_rule(QListView *const v,
                                     QStringListModel *const m) {
      const auto i = selected_rule_row(v);
      if ((i < 0) || (i >= m->rowCount())) {
        return;
      }
      m->removeRow(i);
      // removeRow takes the selection with it: measured on Qt 6.2.4, a list
      // which loses its selected row ends with hasSelection() false even
      // though it still holds rows, so the button of the list would go back
      // after every rule taken. The rule which takes the place of the removed
      // one is therefore selected explicitly, the last rule of the list when
      // the removed one was the last one, which is what the page of the brick
      // does with the list of its flows.
      const auto n = m->rowCount();
      if (n == 0) {
        return;
      }
      v->selectionModel()->setCurrentIndex(
          m->index(std::min(i, n - 1), 0),
          QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }  // end of remove_selected_rule

  }  // end of namespace

  MFrontAddInelasticFlowDialog::MFrontAddInelasticFlowDialog(
      MFrontBehaviourWizard* const p)
      : QDialog(p),
        inelastic_flows(new QComboBox(this)),
        stress_criteria(new QComboBox(this)),
        plastic_potentials(new QComboBox(this)),
        isotropic_hardening_rules_selected(new QListView(this)),
        isotropic_hardening_rules_model(new QStringListModel(this)),
        isotropic_hardening_rules(new QComboBox(this)),
        remove_isotropic_hardening_rule(
            new QPushButton(QObject::tr("Remove"), this)),
        kinematic_hardening_rules_selected(new QListView(this)),
        kinematic_hardening_rules_model(new QStringListModel(this)),
        kinematic_hardening_rules(new QComboBox(this)),
        remove_kinematic_hardening_rule(
            new QPushButton(QObject::tr("Remove"), this)) {
    this->setWindowTitle("Add a new inelastic flow");
    this->isotropic_hardening_rules_selected->setObjectName(
        "isotropic-hardening-rules");
    this->kinematic_hardening_rules_selected->setObjectName(
        "kinematic-hardening-rules");
    this->remove_isotropic_hardening_rule->setObjectName(
        "remove-isotropic-hardening-rule");
    this->remove_kinematic_hardening_rule->setObjectName(
        "remove-kinematic-hardening-rule");
    const auto o = [] {
      auto opts = MFrontBehaviourWizard::DSLGenerationOptions{};
      opts.with_brick = false;
      return opts;
    }();
    const auto dsl = p->getBehaviourDSL(o);
    auto* const vl = new QVBoxLayout;
    if (dsl == nullptr) {
      vl->addWidget(
          new QLabel(QObject::tr("Invalid domain specific language")));
      this->setLayout(vl);
      return;
    }
    const auto& bd = dsl->getBehaviourDescription();
    const auto s = bd.getSymmetryType();
    // inelastic flows
    const auto& iff = mfront::bbrick::InelasticFlowFactory::getFactory();
    auto* const ifl = new QLabel(QObject::tr("Inelastic flow"));
    for (const auto& iflow : iff.getRegistredInelasticFlows()) {
      this->inelastic_flows->addItem(QString::fromStdString(iflow));
    }
    // stress criteria and plastic potential
    this->plastic_potentials->addItem("Associated flow");
    const auto& scf = mfront::bbrick::StressCriterionFactory::getFactory();
    auto* const scl = new QLabel(QObject::tr("Stress criterion"));
    auto* const ppl = new QLabel(QObject::tr("Plastic Potential"));
    for (const auto& scn : scf.getRegistredStressCriteria()) {
      const auto sc = scf.generate(scn);
      const auto ss = sc->getSupportedBehaviourSymmetries();
      if (std::find(ss.begin(), ss.end(), s) != ss.end()) {
        this->stress_criteria->addItem(QString::fromStdString(scn));
        this->plastic_potentials->addItem(QString::fromStdString(scn));
      }
    }
    if (s == mfront::ISOTROPIC) {
      this->stress_criteria->setCurrentText("Mises");
    } else {
      this->stress_criteria->setCurrentText("Hill");
    }
    this->plastic_potentials->setCurrentText("Associated flow");
    /* buttons */
    auto* const bb =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* const gl = new QGridLayout();
    // the three choices keep the whole width of the grid, which the buttons of
    // the hardening rules below them share
    gl->addWidget(ifl, 0, 0);
    gl->addWidget(this->inelastic_flows, 0, 1, 1, 2);
    gl->addWidget(scl, 1, 0);
    gl->addWidget(this->stress_criteria, 1, 1, 1, 2);
    gl->addWidget(ppl, 2, 0);
    gl->addWidget(this->plastic_potentials, 2, 1, 1, 2);
    //
    // The two lists of the selected rules are named by a label of their own, as
    // the three choices above them are: a button which takes a rule back has to
    // say which list it works on.
    auto* const ihrll = new QLabel(QObject::tr("Isotropic hardening rules"));
    auto* const ihrb = new QPushButton(QObject::tr("Add"));
    ihrb->setObjectName("add-isotropic-hardening-rule");
    QObject::connect(ihrb, &QPushButton::pressed, this,
                     &MFrontAddInelasticFlowDialog::addIsotropicHardeningRule);
    QObject::connect(this->remove_isotropic_hardening_rule,
                     &QPushButton::pressed, this,
                     &MFrontAddInelasticFlowDialog::
                         removeIsotropicHardeningRule);
    const auto& ihrf =
        mfront::bbrick::IsotropicHardeningRuleFactory::getFactory();
    for (const auto& ihrn : ihrf.getRegistredIsotropicHardeningRules()) {
      this->isotropic_hardening_rules->addItem(QString::fromStdString(ihrn));
    }
    setup_selected_rules_list(this->isotropic_hardening_rules_selected,
                              this->isotropic_hardening_rules_model);
    gl->addWidget(ihrll, 3, 0, 1, 3, Qt::AlignHCenter);
    gl->addWidget(this->isotropic_hardening_rules_selected, 4, 0, 1, 3);
    gl->addWidget(this->isotropic_hardening_rules, 5, 0);
    gl->addWidget(ihrb, 5, 1);
    gl->addWidget(this->remove_isotropic_hardening_rule, 5, 2);
    //
    auto* const khrll = new QLabel(QObject::tr("Kinematic hardening rules"));
    auto* const khrb = new QPushButton(QObject::tr("Add"));
    khrb->setObjectName("add-kinematic-hardening-rule");
    QObject::connect(khrb, &QPushButton::pressed, this,
                     &MFrontAddInelasticFlowDialog::addKinematicHardeningRule);
    QObject::connect(this->remove_kinematic_hardening_rule,
                     &QPushButton::pressed, this,
                     &MFrontAddInelasticFlowDialog::
                         removeKinematicHardeningRule);
    const auto& khrf =
        mfront::bbrick::KinematicHardeningRuleFactory::getFactory();
    for (const auto& khrn : khrf.getRegistredKinematicHardeningRules()) {
      this->kinematic_hardening_rules->addItem(QString::fromStdString(khrn));
    }
    setup_selected_rules_list(this->kinematic_hardening_rules_selected,
                              this->kinematic_hardening_rules_model);
    gl->addWidget(khrll, 6, 0, 1, 3, Qt::AlignHCenter);
    gl->addWidget(this->kinematic_hardening_rules_selected, 7, 0, 1, 3);
    gl->addWidget(this->kinematic_hardening_rules, 8, 0);
    gl->addWidget(khrb, 8, 1);
    gl->addWidget(this->remove_kinematic_hardening_rule, 8, 2);
    vl->addLayout(gl);
    vl->addWidget(bb);
    this->setLayout(vl);
    // A button which takes a rule back works on the selected rule, so it is the
    // selection which decides whether it has anything to work on. The
    // connection is made once the models are set: a view takes a new selection
    // model with each model it is given, and a list built without one has none.
    QObject::connect(this->isotropic_hardening_rules_selected->selectionModel(),
                     &QItemSelectionModel::selectionChanged, this,
                     &MFrontAddInelasticFlowDialog::
                         updateHardeningRulesButtons);
    QObject::connect(this->kinematic_hardening_rules_selected->selectionModel(),
                     &QItemSelectionModel::selectionChanged, this,
                     &MFrontAddInelasticFlowDialog::
                         updateHardeningRulesButtons);
    // both lists are empty and no button has a rule to take back
    this->updateHardeningRulesButtons();
  }  // end of
     // MFrontAddInelasticFlowDialog::MFrontAddInelasticFlowDialog

  void MFrontAddInelasticFlowDialog::setInelasticFlowDescription(
      const InelasticFlowDescription& d) {
    this->setWindowTitle(QObject::tr("Modify an inelastic flow"));
    select_option(this->inelastic_flows, d.inelastic_flow);
    select_option(this->stress_criteria, d.stress_criterion);
    if (d.plastic_potential.isEmpty()) {
      select_option(this->plastic_potentials, "Associated flow");
    } else {
      select_option(this->plastic_potentials, d.plastic_potential);
    }
    auto* const ihrm = this->isotropic_hardening_rules_model;
    auto* const khrm = this->kinematic_hardening_rules_model;
    // the description says what the two lists hold, so they are rewritten whole
    ihrm->setStringList(d.isotropic_hardening_rules);
    khrm->setStringList(d.kinematic_hardening_rules);
    // a rewrite selects nothing and says nothing about it: the buttons are told
    // here and not left to the signal of the selection, which answers no such
    // change
    this->updateHardeningRulesButtons();
  }  // end of
     // MFrontAddInelasticFlowDialog::setInelasticFlowDescription

  MFrontAddInelasticFlowDialog::InelasticFlowDescription
  MFrontAddInelasticFlowDialog::getInelasticFlowDescription() const {
    InelasticFlowDescription d;
    d.inelastic_flow = this->inelastic_flows->currentText();
    d.stress_criterion = this->stress_criteria->currentText();
    const auto pp = this->plastic_potentials->currentText();
    if (pp != "Associated flow") {
      d.plastic_potential = pp;
    }
    d.isotropic_hardening_rules =
        this->isotropic_hardening_rules_model->stringList();
    d.kinematic_hardening_rules =
        this->kinematic_hardening_rules_model->stringList();
    return d;
  }  // end of
     // MFrontAddInelasticFlowDialog::getInelasticFlowDescription

  void MFrontAddInelasticFlowDialog::addIsotropicHardeningRule() {
    append_selected_rule(this->isotropic_hardening_rules_selected,
                         this->isotropic_hardening_rules_model,
                         this->isotropic_hardening_rules->currentText());
    this->updateHardeningRulesButtons();
  }  // end of
     // MFrontAddInelasticFlowDialog::addIsotropicHardeningRule

  void MFrontAddInelasticFlowDialog::removeIsotropicHardeningRule() {
    remove_selected_rule(this->isotropic_hardening_rules_selected,
                         this->isotropic_hardening_rules_model);
    this->updateHardeningRulesButtons();
  }  // end of
     // MFrontAddInelasticFlowDialog::removeIsotropicHardeningRule

  void MFrontAddInelasticFlowDialog::addKinematicHardeningRule() {
    append_selected_rule(this->kinematic_hardening_rules_selected,
                         this->kinematic_hardening_rules_model,
                         this->kinematic_hardening_rules->currentText());
    this->updateHardeningRulesButtons();
  }  // end of
     // MFrontAddInelasticFlowDialog::addKinematicHardeningRule

  void MFrontAddInelasticFlowDialog::removeKinematicHardeningRule() {
    remove_selected_rule(this->kinematic_hardening_rules_selected,
                         this->kinematic_hardening_rules_model);
    this->updateHardeningRulesButtons();
  }  // end of
     // MFrontAddInelasticFlowDialog::removeKinematicHardeningRule

  void MFrontAddInelasticFlowDialog::updateHardeningRulesButtons() {
    // a button which takes a rule back works on the selected rule: an empty
    // list, and a list whose rules are all deselected, leaves it with nothing
    // to do
    this->remove_isotropic_hardening_rule->setEnabled(
        selected_rule_row(this->isotropic_hardening_rules_selected) >= 0);
    this->remove_kinematic_hardening_rule->setEnabled(
        selected_rule_row(this->kinematic_hardening_rules_selected) >= 0);
  }  // end of
     // MFrontAddInelasticFlowDialog::updateHardeningRulesButtons

  MFrontAddInelasticFlowDialog::~MFrontAddInelasticFlowDialog() = default;

}  // end of namespace tfel::gui
