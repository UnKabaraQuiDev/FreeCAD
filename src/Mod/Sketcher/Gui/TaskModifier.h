// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

namespace Gui::TaskView
{
class TaskDialog;
}

namespace SketcherGui
{
class ViewProviderModifier;
Gui::TaskView::TaskDialog* createModifierDialog(ViewProviderModifier& provider);
}  // namespace SketcherGui
