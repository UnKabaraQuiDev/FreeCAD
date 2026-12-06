// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Mod/Part/Gui/ViewProvider2DObject.h>

namespace SketcherGui
{

class ViewProviderModifier: public PartGui::ViewProvider2DObject
{
    using inherited = PartGui::ViewProvider2DObject;
    PROPERTY_HEADER_WITH_OVERRIDE(SketcherGui::ViewProviderModifier);

public:
    bool doubleClicked() override;
    void setupContextMenu(QMenu* menu, QObject* receiver, const char* member) override;
    std::vector<App::DocumentObject*> claimChildren() const override;

    Part::TopoShape getRenderedShape() const override;
    const char* getDefaultDisplayMode() const override;
    std::string getElement(const SoDetail* detail) const override;
    SoDetail* getDetail(const char* element) const override;

protected:
    bool setEdit(int mode) override;
    void unsetEdit(int mode) override;

private:
    bool showInternals() const;
};

}  // namespace SketcherGui
