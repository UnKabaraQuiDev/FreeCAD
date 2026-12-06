// SPDX-License-Identifier: LGPL-2.1-or-later

#include "TaskModifier.h"
#include "ViewProviderModifier.h"

#include <algorithm>
#include <map>

#include <App/Document.h>
#include <App/DocumentObserver.h>
#include <Gui/Application.h>
#include <Gui/ComboLinks.h>
#include <Gui/Document.h>
#include <Gui/Selection/Selection.h>
#include <Gui/TaskView/TaskDialog.h>
#include <Gui/View3DInventor.h>
#include <Mod/Part/App/CircularPatternExtension.h>
#include <Mod/Part/App/PathPatternExtension.h>
#include <Mod/Part/App/PointPatternExtension.h>
#include <Mod/Part/App/PolarPatternExtension.h>
#include <Mod/Part/Gui/PatternCircularParametersWidget.h>
#include <Mod/Part/Gui/PatternParametersWidget.h>
#include <Mod/Part/Gui/PatternPathParametersWidget.h>
#include <Mod/Part/Gui/PatternPointParametersWidget.h>
#include <Mod/Part/Gui/TaskPatternParameters.h>
#include <Mod/Sketcher/App/FeatureMirrored.h>
#include <Mod/Sketcher/App/FeatureProject.h>

#include "ui_ModifierParameters.h"
#include "ui_ModifierProfiles.h"

namespace SketcherGui
{
namespace
{

class TaskModifier final: public Gui::TaskView::TaskDialog, private PartGui::TaskPatternParameters
{
    Q_DECLARE_TR_FUNCTIONS(SketcherGui::TaskModifier)

public:
    explicit TaskModifier(ViewProviderModifier& provider)
        : feature(provider.getObject())
    {
        auto* profilePanel = new QWidget;
        auto* operationPanel = new QWidget;
        profiles.setupUi(profilePanel);
        parameters.setupUi(operationPanel);
        associateToObject3dView(provider.getObject());
        setAutoCloseOnDeletedDocument(true);

        auto* modifier = feature.getObjectAs<Sketcher::Feature>();
        auto* doc = modifier->getDocument();
        if (doc->getBookedTransactionID() == App::NullTransaction) {
            doc->openTransaction(tr("Edit sketch modifier").toStdString());
        }
        transaction = doc->getBookedTransactionID();
        for (auto* original : modifier->Originals.getValues()) {
            showProfile(original);
        }
        for (auto* original : modifier->ProfileSubelements.getValues()) {
            showProfile(original);
        }

        profiles.makeInternals->setChecked(modifier->MakeInternals.getValue());
        connect(profiles.makeInternals, &QCheckBox::toggled, this, [this](bool enabled) {
            if (auto* modifier = feature.getObjectAs<Sketcher::Feature>()) {
                modifier->MakeInternals.setValue(enabled);
                recomputePatternFeature();
            }
        });
        connect(profiles.useSelection, &QPushButton::clicked, this, &TaskModifier::useProfiles);

        parameters.secondParameters->hide();
        parameters.includeOriginal->hide();
        setupOperation(provider, operationPanel, *modifier);
        addTaskBox(profilePanel);
        addTaskBox(operationPanel);

        connect(parameters.useReference, &QPushButton::clicked, this, &TaskModifier::useReference);
        connect(parameters.clearReference, &QPushButton::clicked, this, [this]() {
            if (auto* property = activeProperty()) {
                property->setValue(nullptr);
                refreshReference();
                recomputePatternFeature();
            }
        });
        refreshProfiles();
        refreshReference();
    }

    bool accept() override
    {
        auto* modifier = feature.getObjectAs<Sketcher::Feature>();
        if (!modifier) {
            return reject();
        }
        applyPatternParameters(modifier);
        cancelPendingUpdate();
        recomputePatternFeature();
        if (!modifier->isValid()) {
            return false;
        }
        for (const auto& hidden : shownProfiles) {
            if (auto* object = hidden.getObject()) {
                object->Visibility.setValue(false);
            }
        }
        auto* doc = modifier->getDocument();
        finished = true;
        if (doc->getBookedTransactionID() == transaction) {
            doc->commitTransaction();
        }
        resetEdit(doc);
        return true;
    }

    bool reject() override
    {
        cancelPendingUpdate();
        finished = true;
        if (auto* doc = feature.getDocument()) {
            resetEdit(doc);
            rollback(doc);
        }
        return true;
    }

    void closed() override
    {
        cancelPendingUpdate();
        if (!finished) {
            if (auto* doc = feature.getDocument()) {
                rollback(doc);
            }
        }
    }

private:
    void setupOperation(ViewProviderModifier& provider, QWidget* panel, Sketcher::Feature& modifier)
    {
        auto* first = parameters.firstParameters;
        auto* second = parameters.secondParameters;

        if (auto* mirror = freecad_cast<Sketcher::Mirrored*>(&modifier)) {
            simpleReference = &mirror->MirrorPlane;
            panel->setWindowTitle(tr("Mirror parameters"));
            parameters.includeOriginal->show();
            parameters.includeOriginal->setChecked(mirror->IncludeOriginal.getValue());
            connect(parameters.includeOriginal, &QCheckBox::toggled, this, [this](bool enabled) {
                if (auto* mirror = feature.getObjectAs<Sketcher::Mirrored>()) {
                    mirror->IncludeOriginal.setValue(enabled);
                    recomputePatternFeature();
                }
            });
        }
        else if (auto* project = freecad_cast<Sketcher::Project*>(&modifier)) {
            panel->setWindowTitle(tr("Projection parameters"));
            simpleReference = &project->ProjectPlane;
        }
        else if (auto* circular = modifier.getExtension<Part::CircularPatternExtension>()) {
            panel->setWindowTitle(tr("Circular pattern parameters"));
            setupCircularPatternParameterUI(
                panel,
                first,
                this,
                &circular->Axis,
                &circular->RadialDistance,
                &circular->TangentialDistance,
                &circular->NumberCircles,
                &circular->Symmetry,
                &circular->StartAtShape,
                &circular->BinormalAxis,
                &circular->FlipBinormalAxis
            );
            auto* widget = getCircularParametersWidget();
            references.emplace(widget->getAxisWidget(), &circular->Axis);
            references.emplace(widget->getBinormalAxisWidget(), &circular->BinormalAxis);
        }
        else if (auto* path = modifier.getExtension<Part::PathPatternExtension>()) {
            panel->setWindowTitle(tr("Path pattern parameters"));
            setupPathPatternParameterUI(
                panel,
                first,
                this,
                &path->Path,
                &path->Count,
                &path->SpacingMode,
                &path->Spacing,
                &path->StartOffset,
                &path->EndOffset,
                &path->CyclicOffset,
                &path->ReversePath,
                &path->Align,
                &path->TangentAxis,
                &path->FlipTangentAxis,
                &path->VerticalAxis,
                &path->FlipVerticalAxis,
                &path->OriginPointIndex,
                &path->RelativeToFirst
            );
            auto* widget = getPathParametersWidget();
            references.emplace(widget->getPathWidget(), &path->Path);
            references.emplace(widget->getTangentAxisWidget(), &path->TangentAxis);
            references.emplace(widget->getVerticalAxisWidget(), &path->VerticalAxis);
        }
        else if (auto* point = modifier.getExtension<Part::PointPatternExtension>()) {
            panel->setWindowTitle(tr("Point pattern parameters"));
            setupPointPatternParameterUI(
                panel,
                first,
                this,
                &point->PointObject,
                &point->RelativeToFirst,
                &point->OriginPointIndex
            );
            references.emplace(getPointParametersWidget(), &point->PointObject);
        }
        else {
            auto* linear = modifier.getExtension<Part::LinearPatternExtension>();
            auto* polar = modifier.getExtension<Part::PolarPatternExtension>();
            panel->setWindowTitle(
                linear ? tr("Linear pattern parameters") : tr("Polar pattern parameters")
            );
            auto* view = freecad_cast<Gui::View3DInventor*>(provider.getDocument()->getActiveView());
            setupPatternParameterUI(panel, first, second, view ? view->getViewer() : nullptr, this);
            if (linear) {
                second->show();
                references.emplace(getPrimaryParametersWidget(), &linear->Direction);
                references.emplace(getSecondaryParametersWidget(), &linear->Direction2);
            }
            else if (polar) {
                references.emplace(getPrimaryParametersWidget(), &polar->Axis);
            }
        }
        updatePatternParameterUI();
    }

    void useProfiles()
    {
        auto* modifier = feature.getObjectAs<Sketcher::Feature>();
        if (!modifier) {
            return;
        }
        const bool projecting = modifier->isDerivedFrom<Sketcher::Project>();
        std::vector<App::DocumentObject*> originals;
        std::vector<App::DocumentObject*> owners;
        std::vector<std::string> names;
        for (const auto& item : Gui::Selection().getSelectionEx(feature.getDocumentName().c_str())) {
            auto* object = const_cast<App::DocumentObject*>(item.getObject());
            if (!object || object == modifier || object->isInOutListRecursive(modifier)) {
                continue;
            }
            const auto& subnames = item.getSubNames();
            if (object->isDerivedFrom<Part::Part2DObject>()) {
                originals.push_back(object);
            }
            else if (!projecting || subnames.empty() || !object->isDerivedFrom<Part::Feature>()) {
                continue;
            }
            for (const auto& name : subnames) {
                owners.push_back(object);
                names.push_back(name);
            }
            showProfile(object);
        }
        if (originals.empty() && owners.empty()) {
            parameters.status->setText(tr("Select at least one profile or supported subelement."));
            return;
        }
        modifier->Originals.setValues(originals);
        modifier->ProfileSubelements.setValues(owners, names);
        refreshProfiles();
        recomputePatternFeature();
    }

    void useReference()
    {
        auto* property = activeProperty();
        const auto selection = Gui::Selection().getSelectionEx(feature.getDocumentName().c_str());
        if (!property || selection.size() != 1) {
            parameters.status->setText(tr("Select a reference from one object."));
            return;
        }

        auto* object = const_cast<App::DocumentObject*>(selection.front().getObject());
        auto* modifier = feature.getObject();
        if (!object || !modifier || object == modifier || object->isInOutListRecursive(modifier)) {
            parameters.status->setText(tr("Select a reference that does not depend on the modifier."));
            return;
        }
        const auto& names = selection.front().getSubNames();
        property->setValue(object, names);
        refreshReference();
        recomputePatternFeature();
    }

    void refreshProfiles()
    {
        profiles.profiles->clear();
        if (auto* modifier = feature.getObjectAs<Sketcher::Feature>()) {
            const auto& owners = modifier->ProfileSubelements.getValues();
            const auto& names = modifier->ProfileSubelements.getSubValues();
            for (auto* object : modifier->Originals.getValues()) {
                if (!std::ranges::contains(owners, object)) {
                    profiles.profiles->addItem(QString::fromUtf8(object->Label.getValue()));
                }
            }
            for (std::size_t i = 0; i < owners.size(); ++i) {
                if (owners[i]) {
                    profiles.profiles->addItem(QStringLiteral("%1 · %2").arg(
                        QString::fromUtf8(owners[i]->Label.getValue()),
                        QString::fromStdString(names[i])
                    ));
                }
            }
        }
    }

    void refreshReference()
    {
        updatePatternParameterUI();
        auto* property = activeProperty();
        auto* object = property ? property->getValue() : nullptr;
        parameters.useReference->setEnabled(property != nullptr);
        parameters.clearReference->setEnabled(object != nullptr);
        if (!object) {
            parameters.referenceValue->setText(tr("No reference selected"));
            return;
        }
        QString label = QString::fromUtf8(object->Label.getValue());
        for (const auto& name : property->getSubValues()) {
            if (!name.empty()) {
                label += QStringLiteral(" · ") + QString::fromStdString(name);
            }
        }
        parameters.referenceValue->setText(label);
    }

    App::PropertyLinkSub* activeProperty() const
    {
        if (!feature.getObject()) {
            return nullptr;
        }
        const auto it = references.find(getActiveDirectionWidget());
        return it == references.end() ? simpleReference : it->second;
    }

    void showProfile(App::DocumentObject* object)
    {
        if (object && !object->Visibility.getValue()) {
            shownProfiles.emplace_back(object);
            object->Visibility.setValue(true);
        }
    }

    void resetEdit(App::Document* doc)
    {
        if (auto* guiDoc = Gui::Application::Instance->getDocument(doc)) {
            guiDoc->resetEdit();
        }
    }

    void rollback(App::Document* doc)
    {
        if (transaction != App::NullTransaction && doc->getBookedTransactionID() == transaction) {
            doc->abortTransaction();
        }
    }

    App::DocumentObject* getPatternObject() const override
    {
        return feature.getObject();
    }

    void fillDirectionCombo(
        Gui::ComboLinks& combo,
        Part::LinearPatternDirection direction,
        bool allowEmpty
    ) override
    {
        const bool linear = getPatternObject()->getExtension<Part::LinearPatternExtension>();
        const QString label = linear
            ? (direction == Part::LinearPatternDirection::First ? tr("Sketch X axis")
                                                                : tr("Sketch Y axis"))
            : (allowEmpty ? tr("Automatic") : tr("Default direction"));
        combo.addLink(nullptr, "", label, PartGui::PatternReferenceWidget::DefaultDirectionUserData);
        combo.addLink(
            nullptr,
            "",
            tr("Select reference…"),
            PartGui::PatternReferenceWidget::SelectReferenceUserData
        );
    }

    void onReferenceSelectionRequested() override
    {
        if (auto* widget = getActiveDirectionWidget()) {
            widget->updateReferenceUI();
        }
        parameters.useReference->setEnabled(true);
        parameters.clearReference->setEnabled(activeProperty() && activeProperty()->getValue());
        parameters.referenceValue->setText(
            tr("Select a reference in the view or tree, then use it here.")
        );
    }

    void onPatternParametersChanged() override
    {
        kickUpdateViewTimer();
    }

    void setupPatternTransaction() override
    {}

    void recomputePatternFeature() override
    {
        if (auto* modifier = feature.getObjectAs<Sketcher::Feature>()) {
            modifier->getDocument()->recomputeFeature(modifier);
            parameters.status->setText(
                modifier->isValid() ? QString() : QString::fromUtf8(modifier->getStatusString())
            );
        }
    }

    App::DocumentObjectT feature;
    int transaction = App::NullTransaction;
    bool finished = false;
    std::vector<App::DocumentObjectT> shownProfiles;
    App::PropertyLinkSub* simpleReference = nullptr;
    std::map<PartGui::PatternReferenceWidget*, App::PropertyLinkSub*> references;
    Ui::ModifierProfiles profiles;
    Ui::ModifierParameters parameters;
};

}  // namespace

Gui::TaskView::TaskDialog* createModifierDialog(ViewProviderModifier& provider)
{
    return new TaskModifier(provider);
}

}  // namespace SketcherGui
