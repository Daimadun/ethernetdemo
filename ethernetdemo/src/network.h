/*
 * Network management interface
 * EdgeBox-ESP-100 Ethernet
 */

#ifndef NETWORK_H
#define NETWORK_H

#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>

/**
 * @brief États réseau possibles
 */
typedef enum {
    NET_STATE_INIT = 0,           /* Initialisation */
    NET_STATE_INTERFACE_UP,       /* Interface UP (logique) */
    NET_STATE_CARRIER_ON,         /* Carrier détecté (physique) */
    NET_STATE_DHCP_REQUESTING,    /* DHCP en cours */
    NET_STATE_DHCP_BOUND,         /* IP obtenue */
    NET_STATE_READY,              /* Réseau opérationnel */
    NET_STATE_ERROR               /* Erreur */
} network_state_t;

/**
 * @brief Structure de gestion réseau
 */
struct network_manager {
    struct net_if *iface;
    network_state_t state;
    bool carrier_ok;
    bool dhcp_bound;
    struct in_addr ip_addr;
    struct in_addr netmask;
    struct in_addr gateway;
    uint32_t lease_time;
};

/**
 * @brief Initialise le gestionnaire réseau
 * 
 * @return 0 en cas de succès, code d'erreur sinon
 */
int network_init(void);

/**
 * @brief Récupère l'état actuel du réseau
 * 
 * @return État réseau
 */
network_state_t network_get_state(void);

/**
 * @brief Vérifie si le réseau est opérationnel
 * 
 * @return true si réseau prêt
 */
bool network_is_ready(void);

/**
 * @brief Récupère l'adresse IP
 * 
 * @param addr Buffer pour stocker l'adresse (format string)
 * @param len Taille du buffer
 * @return 0 en cas de succès
 */
int network_get_ip_address(char *addr, size_t len);

/**
 * @brief Affiche les statistiques réseau
 */
void network_print_stats(void);

/**
 * @brief Récupère le gestionnaire réseau
 * 
 * @return Pointeur vers le gestionnaire
 */
struct network_manager *network_get_manager(void);

/**
 * @brief Configure une IP statique
 * 
 * @param ip_addr Adresse IP (ex: "192.168.1.100")
 * @param netmask Masque réseau (ex: "255.255.255.0")
 * @param gateway Passerelle (ex: "192.168.1.1")
 * @return 0 en cas de succès
 */
int network_set_static_ip(const char *ip_addr,
                          const char *netmask,
                          const char *gateway);

#endif /* NETWORK_H */