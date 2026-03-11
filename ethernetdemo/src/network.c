/*
 * Network management implementation
 * EdgeBox-ESP-100 Ethernet
 * FIXED FOR ZEPHYR 3.7.0
 */

#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_core.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/ethernet.h>
#include <zephyr/net/dhcpv4.h>
#include <zephyr/logging/log.h>

#include "network.h"

LOG_MODULE_REGISTER(network, LOG_LEVEL_INF);

/* Gestionnaire réseau global */
static struct network_manager net_mgr = {
    .state = NET_STATE_INIT,
    .carrier_ok = false,
    .dhcp_bound = false,
};

/* Callback pour événements réseau */
static struct net_mgmt_event_callback net_mgmt_cb;

/* Prototypes internes */
static void net_event_handler(struct net_mgmt_event_callback *cb,
                              uint32_t mgmt_event,
                              struct net_if *iface);
static void update_network_state(void);
static int configure_static_ip(struct net_if *iface,
                               const char *ip_addr,
                               const char *netmask,
                               const char *gateway);

/**
 * @brief Handler pour tous les événements réseau
 */
static void net_event_handler(struct net_mgmt_event_callback *cb,
                              uint32_t mgmt_event,
                              struct net_if *iface)
{
    switch (mgmt_event) {
    
    case NET_EVENT_IF_UP:
        LOG_INF("🔼 Interface UP (logique)");
        if (net_mgr.state < NET_STATE_INTERFACE_UP) {
            net_mgr.state = NET_STATE_INTERFACE_UP;
        }
        /* Vérifier immédiatement le carrier */
        if (net_if_is_carrier_ok(iface)) {
            net_mgr.carrier_ok = true;
            if (net_mgr.state < NET_STATE_CARRIER_ON) {
                net_mgr.state = NET_STATE_CARRIER_ON;
            }
            LOG_INF("✅ Carrier detected (cable connected)");
        }
        break;
        
    case NET_EVENT_IF_DOWN:
        LOG_WRN("🔽 Interface DOWN (logique)");
        net_mgr.state = NET_STATE_INIT;
        net_mgr.carrier_ok = false;
        net_mgr.dhcp_bound = false;
        break;
    
    case NET_EVENT_IPV4_DHCP_START:
        LOG_INF("🔄 DHCP: Démarrage");
        net_mgr.state = NET_STATE_DHCP_REQUESTING;
        break;
        
    case NET_EVENT_IPV4_DHCP_BOUND: {
        /* En mode DHCP, l'événement DHCP_BOUND signale juste
         * que DHCP a réussi. L'IP sera récupérée via ADDR_ADD */
        LOG_INF("🌐 DHCP BOUND event received");
        net_mgr.dhcp_bound = true;
        net_mgr.state = NET_STATE_DHCP_BOUND;
        update_network_state();
        break;
    }
    
    case NET_EVENT_IPV4_ADDR_ADD: {
        struct net_if_addr *if_addr = (struct net_if_addr *)cb->info;
        char addr_str[NET_IPV4_ADDR_LEN];
        
        if (if_addr && if_addr->address.family == AF_INET) {
            net_addr_ntop(AF_INET,
                         &if_addr->address.in_addr,
                         addr_str, sizeof(addr_str));
            LOG_INF("➕ IPv4 address added: %s", addr_str);
            
            /* Sauvegarder l'adresse IP */
            net_ipaddr_copy(&net_mgr.ip_addr, &if_addr->address.in_addr);
            
            /* En mode statique OU quand DHCP a déjà signalé BOUND */
            #ifdef CONFIG_NET_CONFIG_NEED_IPV4
            if (!net_mgr.dhcp_bound) {
                net_mgr.dhcp_bound = true;
                net_mgr.state = NET_STATE_DHCP_BOUND;
            }
            #endif
            
            update_network_state();
        }
        break;
    }
    
    case NET_EVENT_IPV4_ADDR_DEL:
        LOG_WRN("➖ IPv4 address removed");
        net_mgr.dhcp_bound = false;
        break;
        
    default:
        break;
    }
}

/**
 * @brief Met à jour l'état global du réseau
 */
static void update_network_state(void)
{
    /* Vérifier le carrier manuellement */
    if (net_mgr.iface) {
        net_mgr.carrier_ok = net_if_is_carrier_ok(net_mgr.iface);
    }
    
    if (net_mgr.carrier_ok && net_mgr.dhcp_bound) {
        if (net_mgr.state != NET_STATE_READY) {
            net_mgr.state = NET_STATE_READY;
            LOG_INF("✨ NETWORK READY");
        }
    }
}

/**
 * @brief Configure une IP statique
 */
static int configure_static_ip(struct net_if *iface,
                               const char *ip_addr,
                               const char *netmask,
                               const char *gateway)
{
    struct in_addr addr, mask, gw;
    struct net_if_addr *ifaddr;
    int ret;
    
    /* Convertir les adresses texte en binaire */
    ret = net_addr_pton(AF_INET, ip_addr, &addr);
    if (ret < 0) {
        LOG_ERR("Invalid IP address: %s", ip_addr);
        return ret;
    }
    
    ret = net_addr_pton(AF_INET, netmask, &mask);
    if (ret < 0) {
        LOG_ERR("Invalid netmask: %s", netmask);
        return ret;
    }
    
    ret = net_addr_pton(AF_INET, gateway, &gw);
    if (ret < 0) {
        LOG_ERR("Invalid gateway: %s", gateway);
        return ret;
    }
    
    /* Configurer l'adresse IP (le netmask sera géré par l'événement) */
    ifaddr = net_if_ipv4_addr_add(iface, &addr, NET_ADDR_MANUAL, 0);
    if (!ifaddr) {
        LOG_ERR("Failed to add IP address");
        return -EINVAL;
    }
    
    /* Configurer la passerelle */
    net_if_ipv4_set_gw(iface, &gw);
    
    LOG_INF("Static IP configured:");
    LOG_INF("  IP:      %s", ip_addr);
    LOG_INF("  Netmask: %s", netmask);
    LOG_INF("  Gateway: %s", gateway);
    
    /* Sauvegarder les infos */
    net_ipaddr_copy(&net_mgr.ip_addr, &addr);
    net_ipaddr_copy(&net_mgr.netmask, &mask);
    net_ipaddr_copy(&net_mgr.gateway, &gw);
    
    return 0;
}

/**
 * @brief Initialise le gestionnaire réseau
 */
int network_init(void)
{
    int ret;
    
    LOG_INF("=== Network Initialization ===");
    
    /* 1. Récupérer l'interface Ethernet par défaut */
    net_mgr.iface = net_if_get_default();
    if (!net_mgr.iface) {
        LOG_ERR("❌ No default network interface found");
        net_mgr.state = NET_STATE_ERROR;
        return -ENODEV;
    }
    
    LOG_INF("Default interface: %p", net_mgr.iface);
    
    /* 2. Enregistrer le callback pour les événements */
    net_mgmt_init_event_callback(&net_mgmt_cb,
                                 net_event_handler,
                                 NET_EVENT_IF_UP |
                                 NET_EVENT_IF_DOWN |
                                 NET_EVENT_IPV4_DHCP_START |
                                 NET_EVENT_IPV4_DHCP_BOUND |
                                 NET_EVENT_IPV4_ADDR_ADD |
                                 NET_EVENT_IPV4_ADDR_DEL);
    net_mgmt_add_event_callback(&net_mgmt_cb);
    
    LOG_INF("Network event callbacks registered");
    
    /* 3. Monter l'interface réseau */
    ret = net_if_up(net_mgr.iface);
    if (ret < 0) {
        LOG_ERR("❌ Failed to bring interface UP: %d", ret);
        net_mgr.state = NET_STATE_ERROR;
        return ret;
    }
    
    LOG_INF("✅ Interface UP command sent");
    
    /* 4. Configuration IP : DHCP ou STATIC */
#ifdef CONFIG_NET_CONFIG_NEED_IPV4
    /* Mode IP STATIQUE */
    LOG_INF("Using STATIC IP configuration");
    
    ret = configure_static_ip(net_mgr.iface,
                              CONFIG_NET_CONFIG_MY_IPV4_ADDR,
                              CONFIG_NET_CONFIG_MY_IPV4_NETMASK,
                              CONFIG_NET_CONFIG_MY_IPV4_GW);
    if (ret < 0) {
        LOG_ERR("Failed to configure static IP: %d", ret);
        net_mgr.state = NET_STATE_ERROR;
        return ret;
    }
    
    net_mgr.state = NET_STATE_INTERFACE_UP;
    
#else
    /* Mode DHCP */
    LOG_INF("Using DHCP configuration");
    net_dhcpv4_start(net_mgr.iface);
    LOG_INF("🔄 DHCP client started");
    net_mgr.state = NET_STATE_INTERFACE_UP;
#endif
    
    return 0;
}

/**
 * @brief Récupère l'état actuel du réseau
 */
network_state_t network_get_state(void)
{
    return net_mgr.state;
}

/**
 * @brief Vérifie si le réseau est opérationnel
 */
bool network_is_ready(void)
{
    /* Mettre à jour l'état avant de répondre */
    update_network_state();
    return (net_mgr.state == NET_STATE_READY);
}

/**
 * @brief Récupère l'adresse IP
 */
int network_get_ip_address(char *addr, size_t len)
{
    if (!net_mgr.dhcp_bound) {
        return -ENOENT;
    }
    
    return net_addr_ntop(AF_INET, &net_mgr.ip_addr, addr, len) ? 0 : -EINVAL;
}

/**
 * @brief Affiche les statistiques réseau
 */
void network_print_stats(void)
{
    if (!net_mgr.iface) {
        LOG_WRN("No interface available");
        return;
    }
    
    LOG_INF("=== Network Statistics ===");
    
    /* Afficher les infos basiques du réseau */
    if (net_if_is_carrier_ok(net_mgr.iface)) {
        LOG_INF("  Link: UP");
    } else {
        LOG_INF("  Link: DOWN");
    }
    
    if (net_mgr.dhcp_bound) {
        char addr_str[NET_IPV4_ADDR_LEN];
        net_addr_ntop(AF_INET, &net_mgr.ip_addr, addr_str, sizeof(addr_str));
        LOG_INF("  IP: %s", addr_str);
        LOG_INF("  State: READY");
    } else {
        LOG_INF("  State: No IP configured");
    }
    
    /* Note: Detailed packet statistics require CONFIG_NET_STATISTICS
     * and proper statistics structure access which varies by Zephyr version */
}

/**
 * @brief Récupère le gestionnaire réseau
 */
struct network_manager *network_get_manager(void)
{
    return &net_mgr;
}

/**
 * @brief Configure une IP statique (API publique)
 */
int network_set_static_ip(const char *ip_addr,
                          const char *netmask,
                          const char *gateway)
{
    if (!net_mgr.iface) {
        return -ENODEV;
    }
    
    int ret = configure_static_ip(net_mgr.iface, ip_addr, netmask, gateway);
    if (ret == 0) {
        net_mgr.dhcp_bound = true;
        net_mgr.state = NET_STATE_DHCP_BOUND;
        update_network_state();
    }
    
    return ret;
}