#include "menu.h"
#include "BaseMenu.h"
#include "../../res/resource.h"

Menu::Menu() {
    int rootId = addNode(0, "Root", Category, -1);
    int controlId = addNode(rootId, "Control", Category, -1);
    int fd1Id = addNode(rootId, "FD0", Category, -1, MENU_FDD0);
    int fd2Id = addNode(rootId, "FD1", Category, -1, MENU_FDD1);
    int hd1Id = addNode(rootId, "HD0", Category, -1, MENU_HDD0);
    int hd2Id = addNode(rootId, "HD1", Category, -1, MENU_HDD1);
    int cd1Id = addNode(rootId, "CD-ROM", Category, -1, MENU_CDROM0);
    int deviceId = addNode(rootId, "Device", Category, -1);
    int hostId = addNode(rootId, "Host", Category, -1);

    // Control
    addNode(controlId, "Reset", Property, ID_RESET);
    addNode(controlId, "Full Speed", Property, ID_FULL_SPEED);
    addNode(controlId, "Paste", Property, ID_AUTOKEY_START);
    addNode(controlId, "Stop", Property, ID_AUTOKEY_STOP);

    int saveStateId = addNode(controlId, "Save State", Category, -1);
    for (int i = 0; i < 10; i++) {
        addNode(saveStateId, "State " + std::to_string(i), Property, ID_SAVE_STATE0 + i);
    }
    int loadStateId = addNode(controlId, "Load State", Category, -1);
    for (int i = 0; i < 10; i++) {
        addNode(loadStateId, "State " + std::to_string(i), Property, ID_LOAD_STATE0 + i);
    }
    addNode(controlId, "Exit", Property, ID_EXIT);

    // FD0
    addNode(fd1Id, "Insert", Property, ID_OPEN_FD1);
    addNode(fd1Id, "Eject", Property, ID_CLOSE_FD1);
    addNode(fd1Id, "Write Protected", Property, ID_WRITE_PROTECT_FD1);
    addNode(fd1Id, "Recent", Property, ID_RECENT_FD1);

    // FD1
    addNode(fd2Id, "Insert", Property, ID_OPEN_FD2);
    addNode(fd2Id, "Eject", Property, ID_CLOSE_FD2);
    addNode(fd2Id, "Write Protected", Property, ID_WRITE_PROTECT_FD2);
    addNode(fd2Id, "Recent", Property, ID_RECENT_FD2);

    // HD0
    addNode(hd1Id, "Insert", Property, ID_OPEN_HD1);
    addNode(hd1Id, "Eject", Property, ID_CLOSE_HD1);
    addNode(hd1Id, "Recent", Property, ID_RECENT_HD1);

    // HD1
    addNode(hd2Id, "Insert", Property, ID_OPEN_HD2);
    addNode(hd2Id, "Eject", Property, ID_CLOSE_HD2);
    addNode(hd2Id, "Recent", Property, ID_RECENT_HD2);

    // CD-ROM
    addNode(cd1Id, "Insert", Property, ID_OPEN_COMPACT_DISC1);
    addNode(cd1Id, "Eject", Property, ID_CLOSE_COMPACT_DISC1);
    addNode(cd1Id, "Recent", Property, ID_RECENT_COMPACT_DISC1);

    // Device (RAM / SRAM / SASI / SCSI は Phase 2 で拡張)
    int soundId = addNode(deviceId, "Sound", Category, -1);
    addNode(soundId, "Play FDD Noise", Property, ID_VM_SOUND_NOISE_FDD);

    // Host
    addNode(hostId, "Rec Movie 60fps", Property, ID_HOST_REC_MOVIE_60FPS);
    addNode(hostId, "Rec Sound", Property, ID_HOST_REC_SOUND);
    addNode(hostId, "Stop", Property, ID_HOST_REC_STOP);
    addNode(hostId, "Capture Screen", Property, ID_HOST_CAPTURE_SCREEN);

    int mouseId2 = addNode(hostId, "Mouse", Category, -1);
    for (int i = 10; i >= 0; i--) {
        addNode(mouseId2, "Mouse Sensitive " + std::to_string(i), Property, ID_MOUSE_SENSITIVE_0 + i);
    }

    int screenId = addNode(hostId, "Screen", Category, -1);
    int iconSize1 = addNode(screenId, "H System Icon Size", Category, -1);
    for (int i = 0; i < 8; i++) addNode(iconSize1, std::to_string(12 + i * 7), Property, ID_SCREEN_HS_ICON_SIZE_12 + i);
    int iconSize2 = addNode(screenId, "H File Icon Size", Category, -1);
    for (int i = 0; i < 8; i++) addNode(iconSize2, std::to_string(12 + i * 7), Property, ID_SCREEN_HF_ICON_SIZE_12 + i);
    int iconSize3 = addNode(screenId, "V System Icon Size", Category, -1);
    for (int i = 0; i < 8; i++) addNode(iconSize3, std::to_string(12 + i * 7), Property, ID_SCREEN_VS_ICON_SIZE_12 + i);
    int iconSize4 = addNode(screenId, "V File Icon Size", Category, -1);
    for (int i = 0; i < 8; i++) addNode(iconSize4, std::to_string(12 + i * 7), Property, ID_SCREEN_VF_ICON_SIZE_12 + i);

    int marginId1 = addNode(screenId, "Screen Top Margin", Category, -1);
    for (int i = 0; i < 10; i++) addNode(marginId1, std::to_string(i * 30), Property, ID_SCREEN_TOP_MARGIN_0 + i);
    int marginId2 = addNode(screenId, "Screen Bottom Margin", Category, -1);
    for (int i = 0; i < 10; i++) addNode(marginId2, std::to_string(i * 30), Property, ID_SCREEN_BOTTOM_MARGIN_0 + i);

    int filterId = addNode(hostId, "Filter", Category, -1);
    addNode(filterId, "Green Filter", Property, ID_FILTER_GREEN);
    addNode(filterId, "RGB Filter", Property, ID_FILTER_RGB);
    addNode(filterId, "Blur Filter", Property, ID_FILTER_BLUR);
    addNode(filterId, "None", Property, ID_FILTER_NONE);
    addNode(filterId, "DOT Mode", Property, ID_FILTER_DOT);
    addNode(filterId, "SuperImpose Mode", Property, ID_FILTER_SUPERIMPOSE);

    int soundId2 = addNode(hostId, "Sound", Category, -1);
    addNode(soundId2, "Switch On / Off", Property, ID_SOUND_ON);
    addNode(soundId2, "44100Hz", Property, ID_SOUND_FREQ5);
    addNode(soundId2, "48000Hz", Property, ID_SOUND_FREQ6);
    addNode(soundId2, "50msec", Property, ID_SOUND_LATE0);
    addNode(soundId2, "100msec", Property, ID_SOUND_LATE1);
    addNode(soundId2, "200msec", Property, ID_SOUND_LATE2);
    addNode(soundId2, "Realtime Mix", Property, ID_SOUND_STRICT_RENDER);
    addNode(soundId2, "Light Weight Mix", Property, ID_SOUND_LIGHT_RENDER);
}
