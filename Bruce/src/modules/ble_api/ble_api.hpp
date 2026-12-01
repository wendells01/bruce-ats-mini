#ifndef BLE_API_HPP
#define BLE_API_HPP
#if !defined(LITE_VERSION)
#include "services/BLESerialService.h"
#include "services/BatteryService.hpp"

class BLE_API {
public:
    BLE_API();
    bool setup();
    void end();
    void update_mtu(uint16_t mtu);
    void on_disconnect();
#ifdef BRUCE_ATS_MINI
    uint32_t pairing_code() const { return pairingCode; }
    void set_authorized(bool authorized) { serial_service.setAuthorized(authorized); }
#endif

private:
    NimBLEServer *pServer;
#ifdef BRUCE_ATS_MINI
    uint32_t pairingCode = 0;
#endif
    BatteryService battery_service;
    BLESerialService serial_service;
};
#endif
#endif // BLE_API_HPP
