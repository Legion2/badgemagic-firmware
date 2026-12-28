#ifndef __BLE_SETUP_H__
#define __BLE_SETUP_H__

void tmos_clockInit(void);
void ble_hardwareInit(void);
void peripheral_init(void);

void ble_enable_advertise();
void ble_disable_advertise();

// Opens pairing for new devices; pressed again while open, forgets all bonds.
// Safe to call from an interrupt
void ble_pairing_button(void);

#endif /* __BLE_SETUP_H__ */
