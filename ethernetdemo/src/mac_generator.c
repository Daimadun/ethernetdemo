/*
 * MAC Address generator - PRODUCTION
 * Génère une adresse MAC locally administered conforme IEEE 802
 */

#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/ethernet.h>
#include <zephyr/random/random.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(mac_gen, LOG_LEVEL_INF);

/**
 * @brief Génère et configure une MAC address unique
 * 
 * Stratégie :
 * - Bit 0 (LSB octet 0) = 0 : Unicast
 * - Bit 1 (octet 0) = 1 : Locally administered
 * - 5 octets restants : hardware RNG
 * 
 * Format : 0x02:xx:xx:xx:xx:xx
 * 
 * @param iface Interface réseau
 * @return 0 en cas de succès
 */
int generate_unique_mac(struct net_if *iface)
{
    uint8_t mac[6];
    uint32_t r1, r2;
    
    if (!iface) {
        LOG_ERR("Invalid interface");
        return -EINVAL;
    }
    
    /* Récupérer entropie hardware */
    r1 = sys_rand32_get();
    r2 = sys_rand32_get();
    
    /* 
     * Octet 0 : 0x02
     * - Bit 0 (I/G) = 0 : Individual (unicast)
     * - Bit 1 (U/L) = 1 : Locally administered
     */
    mac[0] = 0x02;
    
    /* Octets 1-5 : aléatoire */
    mac[1] = (r1 >> 24) & 0xFF;
    mac[2] = (r1 >> 16) & 0xFF;
    mac[3] = (r1 >> 8) & 0xFF;
    mac[4] = r1 & 0xFF;
    mac[5] = r2 & 0xFF;
    
    /* Configurer la MAC sur l'interface */
    net_if_set_link_addr(iface, mac, sizeof(mac), NET_LINK_ETHERNET);
    
    LOG_INF("MAC Address configured: %02X:%02X:%02X:%02X:%02X:%02X",
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    
    return 0;
}