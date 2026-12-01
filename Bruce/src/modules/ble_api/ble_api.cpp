#if !defined(LITE_VERSION)
#include "ble_api.hpp"
#include <NimBLEDevice.h>
#include "modules/ble/ble_p4_compat.h"
#include <core/USBSerial/USBSerial.h>
#include <globals.h>
#ifdef BRUCE_ATS_MINI
#include <esp_system.h>
#include "core/radio_mem.h"
#endif

BLE_API::BLE_API() = default;

class BLEAPICallback : public NimBLEServerCallbacks {
    BLE_API *api;

    void onConnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo) override {
#ifdef BRUCE_ATS_MINI
        if (pServer->getConnectedCount() > 1) {
            pServer->disconnect(connInfo.getConnHandle());
            return;
        }
#endif
        // 12..24 units = 15..30 ms. Apple rejects the whole request if the minimum
        // is under 15 ms or if max < min + 15 ms, and a rejected request left us on
        // whatever interval iOS picked by itself.
        pServer->updateConnParams(connInfo.getConnHandle(), 12, 24, 0, 400);
#ifdef BRUCE_ATS_MINI
        api->set_authorized(false);
        NimBLEDevice::startSecurity(connInfo.getConnHandle());
#endif
    };

    void onDisconnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo, int reason) override {
        api->on_disconnect();
    };

    void onMTUChange(uint16_t MTU, NimBLEConnInfo &connInfo) override { api->update_mtu(MTU); };

#ifdef BRUCE_ATS_MINI
    uint32_t onPassKeyDisplay() override { return api->pairing_code(); }
    void onAuthenticationComplete(NimBLEConnInfo &connInfo) override {
        bool authorized = connInfo.isEncrypted() && connInfo.isAuthenticated();
        api->set_authorized(authorized);
        if (!authorized) NimBLEDevice::getServer()->disconnect(connInfo.getConnHandle());
    }
#endif

public:
    explicit BLEAPICallback(BLE_API *api) : api(api) {}
};

bool BLE_API::setup() {
#ifdef BRUCE_ATS_MINI
    // Do not tear down an existing BLE session or disconnect Wi-Fi implicitly.
    if (NimBLEDevice::isInitialized() || radioLargestDmaBlock() < RADIO_BLE_MIN_DMA_BLOCK) return false;
#endif
    if (!NimBLEDevice::init("Bruce")) return false;
#ifdef BRUCE_ATS_MINI
    pairingCode = 100000 + (esp_random() % 900000);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    NimBLEDevice::setSecurityAuth(true, true, true);
    NimBLEDevice::setSecurityPasskey(pairingCode);
#endif
    NimBLEDevice::setPower(ESP_PWR_LVL_P9); // 9 dBm, tweak if you want

    // Ask for the largest standard ATT MTU. The central still decides the final
    // value (iOS settles around 185); without this we advertised the NimBLE
    // default and every notification was capped much lower than it had to be.
    NimBLEDevice::setMTU(517);

#if !defined(CONFIG_IDF_TARGET_ESP32)
    // LE 2M PHY roughly doubles the raw throughput. The original ESP32 is BLE 4.2
    // and has no 2M radio, so only offer it where the controller supports it; the
    // peer keeps 1M if it does not.
    NimBLEDevice::setDefaultPhy(
        BLE_GAP_LE_PHY_1M_MASK | BLE_GAP_LE_PHY_2M_MASK,
        BLE_GAP_LE_PHY_1M_MASK | BLE_GAP_LE_PHY_2M_MASK
    );
#endif

    pServer = NimBLEDevice::createServer();
    if (!pServer) {
        NimBLEDevice::deinit(true);
        return false;
    }
    pServer->advertiseOnDisconnect(true);
    pServer->setCallbacks(new BLEAPICallback(this));

    BLEAdvertising *pAdvertising = pServer->getAdvertising();
    if (!pAdvertising) {
        NimBLEDevice::deinit(true);
        pServer = nullptr;
        return false;
    }

    battery_service.setup(pServer);
    serial_service.setup(pServer);
    serialDevice = &serial_service;

    // The 128-bit NUS UUID + the 16-bit battery UUID + the name overflow the
    // 31-byte advertising packet, so use the scan response for the extra data.
    // This keeps the NUS service UUID discoverable, letting the companion app
    // filter on it during scanning.
    pAdvertising->enableScanResponse(true);
    pAdvertising->setName("Bruce");
    pAdvertising->start();
    return true;
}

void BLE_API::update_mtu(uint16_t mtu) {
    battery_service.setMTU(mtu);
    serial_service.setMTU(mtu);
}

void BLE_API::on_disconnect() { serial_service.onDisconnected(); }

void BLE_API::end() {
    battery_service.end();
    serial_service.end();
    BLEDevice::deinit();
    serialDevice = &USBserial;
}
#endif
