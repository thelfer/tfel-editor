/*!
 * \file
 * packages/mfront/include/TFEL/GUI/MFrontAddInelasticFlowDialog.hxx
 * \brief dialog which asks the inelastic flows and hardening rules of a brick.
 * \author Thomas Helfer
 * \date   07/08/2019
 */

#ifndef LIB_TFEL_GUI_MFRONTADDINELASTICFLOWDIALOG_HXX
#define LIB_TFEL_GUI_MFRONTADDINELASTICFLOWDIALOG_HXX

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QDialog>

// forward declarations
class QComboBox;
class QListView;
class QPushButton;
class QStringListModel;

namespace tfel::gui {

  // forward declaration
  struct MFrontBehaviourWizard;

  //! \brief a dialog box used to add variables
  struct MFrontAddInelasticFlowDialog : QDialog {
    /*!
     * \brief a structure containing all the options selected by the
     * user.
     */
    struct InelasticFlowDescription {
      //! \brief name of the inelastic flow
      QString inelastic_flow;
      //! \brief selected stress criterion
      QString stress_criterion;
      //! \brief selected plastic potential (empty if the flow is associated)
      QString plastic_potential;
      //! \brief selected isotropic hardening rules
      QStringList isotropic_hardening_rules;
      //! \brief selected kinematic hardening rules
      QStringList kinematic_hardening_rules;
    };  // end of struct InelasticFlowDescription
    /*!
     * \brief constructor
     * \param[in] p: parent widget
     */
    MFrontAddInelasticFlowDialog(MFrontBehaviourWizard* const);
    /*!
     * \brief preselect the options of an inelastic flow which has already been
     * chosen, so that the dialog is used to modify it and not to ask a new one
     * \param[in] d: description of the inelastic flow to modify
     *
     * \note the window title becomes "Modify an inelastic flow"
     *
     * \note an option which the corresponding list does not hold is added to it
     * and selected: a description names values such a list was built from, and
     * a field left empty would silently drop one of them
     *
     * \note the two lists of hardening rules are rewritten whole, which is how
     * the description says what they hold; the buttons which work on the
     * selected rule are enabled afterwards, a rewrite leaving no selection
     */
    void setInelasticFlowDescription(const InelasticFlowDescription&);
    //! \return the options selected by the user
    InelasticFlowDescription getInelasticFlowDescription() const;
    /*!
     * \brief append the isotropic hardening rule the combo box names to the
     * list of the selected ones, and select it
     *
     * \note nothing is appended when the combo box names nothing: an empty name
     * is a row the list shows as nothing and the generated file as
     * `isotropic_hardening: ""`
     */
    void addIsotropicHardeningRule();
    /*!
     * \brief take the selected isotropic hardening rule out of the list
     *
     * The rule which takes the place of the removed one is selected, the last
     * rule of the list when the removed one was the last one.
     *
     * \note nothing happens when the list selects nothing, which the button of
     * the dialog makes impossible: an empty list has nothing to remove
     */
    void removeIsotropicHardeningRule();
    //! \sa addIsotropicHardeningRule
    void addKinematicHardeningRule();
    //! \sa removeIsotropicHardeningRule
    void removeKinematicHardeningRule();
    //! \brief destructor
    ~MFrontAddInelasticFlowDialog() override;

   protected:
    /*!
     * \brief enable the two buttons which take a hardening rule back when the
     * list they work on selects a rule, disable them when it selects none
     *
     * Each is connected to the selection of its own list, which is what lets a
     * click on the empty space below the rules take it back, and is called
     * whenever a list is rewritten whole, which resets that selection without a
     * word about it.
     */
    void updateHardeningRulesButtons();
    //! list of inelastic flows
    QComboBox* const inelastic_flows;
    //! list of stress criteria
    QComboBox* const stress_criteria;
    //! list of plastic potentials
    QComboBox* const plastic_potentials;
    //! list of selected isotropic hardening rules
    QListView* const isotropic_hardening_rules_selected;
    /*!
     * \brief model of the list of the selected isotropic hardening rules, which
     * the dialog owns: a \c QListView borrows the model it is given (issue #66)
     */
    QStringListModel* const isotropic_hardening_rules_model;
    //! list of available isotropic hardening rules
    QComboBox* const isotropic_hardening_rules;
    /*!
     * \brief button which takes the selected isotropic hardening rule out of
     * the list of the selected ones
     */
    QPushButton* const remove_isotropic_hardening_rule;
    //! list of selected kinematic hardening rules
    QListView* const kinematic_hardening_rules_selected;
    /*!
     * \brief model of the list of the selected kinematic hardening rules, which
     * the dialog owns (issue #66)
     */
    QStringListModel* const kinematic_hardening_rules_model;
    //! list of available kinematic hardening rules
    QComboBox* const kinematic_hardening_rules;
    /*!
     * \brief button which takes the selected kinematic hardening rule out of
     * the list of the selected ones
     */
    QPushButton* const remove_kinematic_hardening_rule;

   private:
    Q_OBJECT

  };  // end of struct MFrontAddInelasticFlowDialog

}  // end of namespace tfel::gui

#endif /* LIB_TFEL_GUI_MFRONTADDINELASTICFLOWDIALOG_HXX */
