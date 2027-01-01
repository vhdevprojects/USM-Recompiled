#include "panel_anim_inst.h"

#include "common.h"
#include "variable.h"

namespace nalPanel {

//0x00743870
bool nalPanelAnim::CheckVersion() const
{
    return this->field_4 == 0x300;
}

int &nalPanelAnim::vtbl_ptr = var<int>(0x0096FC9C);
}  // namespace nalPanel
