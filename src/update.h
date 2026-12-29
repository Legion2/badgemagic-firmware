#ifndef __UPDATE_H__
#define __UPDATE_H__

#include <stdint.h>

#define UPDATE_PACKET 0x80 // set in the first byte of every update packet

/* Handles one 17 byte update packet and returns an ATT status.
 * Does not return when a commit succeeds: the badge restarts into the new image. */
uint8_t update_receive(const uint8_t *packet);

#endif /* __UPDATE_H__ */
