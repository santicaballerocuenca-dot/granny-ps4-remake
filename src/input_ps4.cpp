#include "input_ps4.h"
#include <string.h>
#include <math.h>

#ifdef __ORBIS__
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#endif

static float NormalizeStick(uint8_t raw) {
    float v = ((float)raw - 127.5f) / 127.5f;
    return fabsf(v) < 0.18f ? 0.0f : v;
}

bool PS4InputManager::Init() {
    memset(m_pads, 0, sizeof(m_pads));
#ifdef __ORBIS__
    sceUserServiceInitialize(nullptr);
    scePadInit();

    OrbisUserServiceLoginUserIdList userList;
    memset(&userList, 0, sizeof(userList));
    if (sceUserServiceGetLoginUserIdList(&userList) == 0) {
        int slot = 0;
        for (int i = 0; i < ORBIS_USER_SERVICE_MAX_LOGIN_USERS && slot < MAX_PLAYERS; i++) {
            if (userList.userId[i] != ORBIS_USER_SERVICE_USER_ID_INVALID) {
                m_userIds[slot] = userList.userId[i];
                m_padHandles[slot] = scePadOpen(m_userIds[slot], 0, 0, nullptr);
                if (m_padHandles[slot] >= 0) {
                    m_pads[slot].connected = true;
                }
                slot++;
            }
        }
    }

    // Ensure at least P1 has initial user fallback
    if (m_padHandles[0] < 0) {
        int uid = 0;
        if (sceUserServiceGetInitialUser(&uid) == 0) {
            m_userIds[0] = uid;
            m_padHandles[0] = scePadOpen(uid, 0, 0, nullptr);
            if (m_padHandles[0] >= 0) m_pads[0].connected = true;
        }
    }
#endif
    return true;
}

void PS4InputManager::Poll() {
#ifdef __ORBIS__
    for (int i = 0; i < MAX_PLAYERS; i++) {
        m_pads[i].prevButtons = m_pads[i].buttons;
        if (m_padHandles[i] < 0) continue;

        OrbisPadData data;
        memset(&data, 0, sizeof(data));
        if (scePadReadState(m_padHandles[i], &data) == 0 && data.connected) {
            m_pads[i].connected = true;
            m_pads[i].buttons = data.buttons;
            m_pads[i].moveX = NormalizeStick(data.leftStick.x);
            m_pads[i].moveY = -NormalizeStick(data.leftStick.y); // Up = +1
            m_pads[i].lookX = NormalizeStick(data.rightStick.x);
            m_pads[i].lookY = -NormalizeStick(data.rightStick.y);
            m_pads[i].l2 = (float)data.analogButtons.l2 / 255.0f;
            m_pads[i].r2 = (float)data.analogButtons.r2 / 255.0f;
            if (m_pads[i].l2 > 0.45f) m_pads[i].buttons |= BTN_L2;
            if (m_pads[i].r2 > 0.45f) m_pads[i].buttons |= BTN_R2;
        } else {
            m_pads[i].connected = false;
            m_pads[i].buttons = 0;
            m_pads[i].moveX = m_pads[i].moveY = m_pads[i].lookX = m_pads[i].lookY = 0.0f;
        }
    }
#endif
}

int PS4InputManager::GetConnectedCount() const {
    int c = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (m_pads[i].connected) c++;
    }
    return c;
}
