#ifndef __BADUSB_MENU_H__
#define __BADUSB_MENU_H__

#include "MenuItemInterface.h"

class BadUsbMenu : public MenuItemInterface {

public:
    BadUsbMenu() : MenuItemInterface("BadUSB") {}

    void optionsMenu(void);
    ui::ToolTree tree() override;
    void drawIcon(float scale);

    bool hasTheme() { return bruceConfig.theme.others; }
    const String& themePath() override { return bruceConfig.theme.paths.others; }
};

#endif
