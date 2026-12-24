#ifndef HAKIOS_QRTR_BRIDGE_H
#define HAKIOS_QRTR_BRIDGE_H
#include <sys/types.h>

struct hakios_qrtr_service { uint32_t service, instance, node, port; };

/* adsp.c 提供 */
uint32_t hakios_adsp_qrtr_node(void);                                     /* 5 = DSP 的 node；0 = 未知 */
unsigned hakios_adsp_qrtr_services(struct hakios_qrtr_service *out, unsigned max);   /* 快照，返回条数 */
int hakios_adsp_qrtr_forward(uint32_t type, uint32_t from_node, uint32_t from_port, uint32_t confirm,
                             uint32_t to_node, uint32_t to_port, const void *data, uint32_t length);

/* mpss.c 提供 */
int  hakios_mpss_qrtr_modem_node(uint32_t *node);                          /* 1 = 已知（*node 可为 0） */
int  hakios_mpss_qrtr_forward_to_modem(uint32_t type, uint32_t from_node, uint32_t from_port, uint32_t confirm,
                                       uint32_t to_node, uint32_t to_port, const void *data, uint32_t length);
void hakios_mpss_qrtr_adsp_changed(void);                                  /* adsp 表变了 → 对账/通告 */
#endif
