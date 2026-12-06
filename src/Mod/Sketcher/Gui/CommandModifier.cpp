// SPDX-License-Identifier: LGPL-2.1-or-later

#include <QCoreApplication>
#include <QMessageBox>

#include <App/Document.h>
#include <App/GeoFeatureGroupExtension.h>
#include <Base/Tools.h>
#include <Gui/Application.h>
#include <Gui/Command.h>
#include <Gui/Document.h>
#include <Gui/MainWindow.h>
#include <Gui/Selection/Selection.h>
#include <Mod/Sketcher/App/Feature.h>

#include "ViewProviderModifier.h"

namespace
{

class CmdSketcherModifier final: public Gui::Command
{
public:
    CmdSketcherModifier(
        const char* name,
        const char* type,
        const char* menu,
        const char* tooltip,
        const char* referenceProperty = nullptr,
        bool needsReference = false
    )
        : Gui::Command(name)
        , type(type)
        , referenceProperty(referenceProperty)
        , needsReference(needsReference)
    {
        sAppModule = "Sketcher";
        sGroup = "Sketcher";
        sMenuText = menu;
        sToolTipText = sStatusTip = tooltip;
        eType = AlterDoc;
    }

    const char* className() const override
    {
        return "CmdSketcherModifier";
    }

protected:
    bool isActive() override
    {
        const auto* doc = getActiveGuiDocument();
        return doc && !doc->getInEdit();
    }

    void activated(int) override
    {
        const auto selection = Gui::Selection().getSelectionEx();
        const bool projecting = std::string_view(type) == "Project";
        const App::DocumentObject* reference = nullptr;
        std::vector<std::string> referenceSubnames;
        std::vector<const Gui::SelectionObject*> profiles;
        auto* document = getActiveGuiDocument()->getDocument();

        for (std::size_t i = 0; i < selection.size(); ++i) {
            auto* object = selection[i].getObject();
            if (!object || object->getDocument() != document) {
                continue;
            }

            const auto& subnames = selection[i].getSubNames();
            const bool last = i + 1 == selection.size();
            const bool planarProfile = object->isDerivedFrom<Part::Part2DObject>();
            const bool sketchAxis = subnames.size() == 1
                && (subnames.front() == "H_Axis" || subnames.front() == "V_Axis"
                    || subnames.front() == "N_Axis");
            if (referenceProperty && last && !profiles.empty()
                && (needsReference || !planarProfile || sketchAxis)) {
                reference = object;
                referenceSubnames = subnames;
            }
            else if (
                planarProfile
                || (projecting && !subnames.empty() && object->isDerivedFrom<Part::Feature>())
            ) {
                profiles.push_back(&selection[i]);
            }
        }

        std::string originals = "[";
        std::string sections = "[";
        for (const auto* profile : profiles) {
            const auto object = "App.activeDocument()."
                + std::string(profile->getObject()->getNameInDocument());
            if (profile->getObject()->isDerivedFrom<Part::Part2DObject>()) {
                originals += object + ",";
            }
            if (!profile->getSubNames().empty()) {
                sections += "(" + object + "," + pythonSubnames(profile->getSubNames()) + "),";
            }
        }
        originals += "]";
        sections += "]";

        const auto name = getUniqueObjectName(type);
        std::string objectType = std::string("Sketcher::") + type;
        auto* group = profiles.empty()
            ? nullptr
            : App::GeoFeatureGroupExtension::getGroupOfObject(profiles.front()->getObject());
        openCommand(QT_TRANSLATE_NOOP("Command", "Create sketch modifier"));
        doCommand(Doc, "App.activeDocument().addObject('%s', '%s')", objectType.c_str(), name.c_str());
        if (group) {
            doCommand(
                Doc,
                "App.activeDocument().%s.addObject(App.activeDocument().%s)",
                group->getNameInDocument(),
                name.c_str()
            );
        }
        doCommand(Doc, "App.activeDocument().%s.Originals = %s", name.c_str(), originals.c_str());
        if (sections != "[]") {
            doCommand(
                Doc,
                "App.activeDocument().%s.ProfileSubelements = %s",
                name.c_str(),
                sections.c_str()
            );
        }
        if (reference) {
            doCommand(
                Doc,
                "App.activeDocument().%s.%s = (App.activeDocument().%s, %s)",
                name.c_str(),
                referenceProperty,
                reference->getNameInDocument(),
                pythonSubnames(referenceSubnames).c_str()
            );
        }
        auto* modifier = document->getObject(name.c_str());
        if (modifier && (profiles.empty() || (needsReference && !reference))) {
            auto* guiDoc = getActiveGuiDocument();
            if (guiDoc->setEdit(guiDoc->getViewProvider(modifier))) {
                return;
            }
            abortCommand();
            return;
        }

        doCommand(Doc, "App.activeDocument().recompute()");
        if (!modifier || !modifier->isValid()) {
            const QString error = modifier ? QString::fromUtf8(modifier->getStatusString())
                                           : QObject::tr("Could not create the sketch modifier.");
            abortCommand();
            QMessageBox::warning(Gui::getMainWindow(), QObject::tr("Sketch Modifier"), error);
            return;
        }
        for (const auto* profile : profiles) {
            if (profile->getSubNames().empty()) {
                doCommand(
                    Gui,
                    "Gui.activeDocument().%s.hide()",
                    profile->getObject()->getNameInDocument()
                );
            }
        }
        commitCommand();
    }

private:
    static std::string pythonSubnames(const std::vector<std::string>& names)
    {
        std::string result = "[";
        for (const auto& name : names) {
            result += "'" + Base::Tools::escapeEncodeString(name) + "',";
        }
        return result + "]";
    }

    const char* type;
    const char* referenceProperty;
    bool needsReference;
};

}  // namespace

void CreateSketcherModifierCommands()
{
    auto& commands = Gui::Application::Instance->commandManager();
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeatureMirror",
        "Mirrored",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Mirror"),
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Select profiles, then optionally a plane, a datum axis, or a face of a non-sketch object."),
        "MirrorPlane"
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeatureLinearPattern",
        "LinearPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Linear Pattern"),
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Select profiles, then optionally a datum axis or a straight edge of a non-sketch object."),
        "Direction"
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeaturePolarPattern",
        "PolarPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Polar Pattern"),
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Select profiles, then optionally a normal axis or a circular edge of a non-sketch object."),
        "Axis"
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeatureCircularPattern",
        "CircularPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Circular Pattern"),
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Select profiles, then optionally a normal axis or a circular edge of a non-sketch object."),
        "Axis"
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeaturePathPattern",
        "PathPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Path Pattern"),
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Select planar profiles, then select a path or path edge."),
        "Path",
        true
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeaturePointPattern",
        "PointPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Point Pattern"),
        QT_TRANSLATE_NOOP(
            "CmdSketcherModifier",
            "Select planar profiles, then select the shape containing the pattern points."
        ),
        "PointObject",
        true
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeatureProject",
        "Project",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Project"),
        QT_TRANSLATE_NOOP(
            "CmdSketcherModifier",
            "Select profiles or shape subelements, then select a target plane or planar face."
        ),
        "ProjectPlane",
        true
    ));
}
