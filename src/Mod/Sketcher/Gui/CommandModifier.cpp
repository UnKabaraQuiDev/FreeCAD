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
        const App::DocumentObject* reference = nullptr;
        std::vector<std::string> referenceSubnames;
        std::vector<const App::DocumentObject*> profiles;
        auto* document = getActiveGuiDocument()->getDocument();

        for (std::size_t i = 0; i < selection.size(); ++i) {
            auto* object = selection[i].getObject();
            if (!object || object->getDocument() != document) {
                continue;
            }

            const auto& subnames = selection[i].getSubNames();
            const bool last = i + 1 == selection.size();
            if (referenceProperty && last && i > 0
                && (needsReference || !subnames.empty()
                    || !object->isDerivedFrom<Part::Part2DObject>())) {
                reference = object;
                referenceSubnames = subnames;
            }
            else if (object->isDerivedFrom<Part::Part2DObject>()) {
                profiles.push_back(object);
            }
        }

        if (profiles.empty() || (needsReference && !reference)) {
            QMessageBox::information(
                Gui::getMainWindow(),
                QObject::tr("Sketch Modifier"),
                QCoreApplication::translate(className(), sToolTipText)
            );
            return;
        }

        std::string originals = "[";
        for (const auto* profile : profiles) {
            originals += "App.activeDocument()." + std::string(profile->getNameInDocument()) + ",";
        }
        originals += "]";

        const auto name = getUniqueObjectName(type);
        std::string objectType = std::string("Sketcher::") + type;
        auto* group = App::GeoFeatureGroupExtension::getGroupOfObject(profiles.front());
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
        if (reference) {
            std::string subnames = "[";
            for (const auto& subname : referenceSubnames) {
                subnames += "'" + Base::Tools::escapeEncodeString(subname) + "',";
            }
            subnames += "]";
            doCommand(
                Doc,
                "App.activeDocument().%s.%s = (App.activeDocument().%s, %s)",
                name.c_str(),
                referenceProperty,
                reference->getNameInDocument(),
                subnames.c_str()
            );
        }
        doCommand(Doc, "App.activeDocument().recompute()");
        auto* modifier = document->getObject(name.c_str());
        if (!modifier || !modifier->isValid()) {
            const QString error = modifier ? QString::fromUtf8(modifier->getStatusString())
                                           : QObject::tr("Could not create the sketch modifier.");
            abortCommand();
            QMessageBox::warning(Gui::getMainWindow(), QObject::tr("Sketch Modifier"), error);
            return;
        }
        for (const auto* profile : profiles) {
            doCommand(Gui, "Gui.activeDocument().%s.hide()", profile->getNameInDocument());
        }
        commitCommand();
    }

private:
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
        QT_TRANSLATE_NOOP(
            "CmdSketcherModifier",
            "Select planar profiles, then optionally a mirror plane, planar face, or in-plane axis."
        ),
        "MirrorPlane"
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeatureLinearPattern",
        "LinearPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Linear Pattern"),
        QT_TRANSLATE_NOOP(
            "CmdSketcherModifier",
            "Select planar profiles, then optionally a straight edge for the direction."
        ),
        "Direction"
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeaturePolarPattern",
        "PolarPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Polar Pattern"),
        QT_TRANSLATE_NOOP(
            "CmdSketcherModifier",
            "Select planar profiles, then optionally a normal axis or circular edge."
        ),
        "Axis"
    ));
    commands.addCommand(new CmdSketcherModifier(
        "Sketcher_FeatureCircularPattern",
        "CircularPattern",
        QT_TRANSLATE_NOOP("CmdSketcherModifier", "Circular Pattern"),
        QT_TRANSLATE_NOOP(
            "CmdSketcherModifier",
            "Select planar profiles, then optionally a normal axis or circular edge."
        ),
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
            "Select planar profiles, then select a target plane or planar face."
        ),
        "ProjectPlane",
        true
    ));
}
