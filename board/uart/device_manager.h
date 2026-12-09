#ifndef DEVICE_MANAGER_H_
#define DEVICE_MANAGER_H_
#include <stdint.h>

typedef struct Dev_Mgmt {
    const char *name;
    int (*Init)(struct Dev_Mgmt *pDev, int baud, char parity, int data_bit, int stop_bit);
    int (*Send)(struct Dev_Mgmt  *pDev, const uint8_t *datas, uint32_t len, int timeout);
    int (*RecvByte)(struct Dev_Mgmt *pDev, uint8_t *data, int timeout);
    int (*Flush)(struct Dev_Mgmt *pDev);
    void *priv_data;
}Dev_Mgmt, *PDev_Mgmt;
struct Dev_Mgmt *GetUARTDevice(const char *name);

#endif
