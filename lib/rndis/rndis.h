#ifndef RNDIS_H_
#define RNDIS_H_

struct netif;

#ifdef __cplusplus
extern "C" {
#endif

int rndis_init(const char *hostname);
void rndis_task(void);
struct netif *rndis_get_netif(void);

#ifdef __cplusplus
}
#endif

#endif
