#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>
/* BACnet */
#include <bacnet/bacdef.h>
#include <bacnet/npdu.h>
#include <bacnet/apdu.h>
#include <bacnet/basic/services.h>
#include <bacnet/basic/object/device.h>
#include <bacnet/datalink/datalink.h>
#include <bacnet/datalink/bip.h>

LOG_MODULE_REGISTER(bacnet_app, LOG_LEVEL_INF);

#define STATIC_IP      "192.168.1.100"
#define STATIC_NM      "255.255.255.0"
#define STATIC_GW      "192.168.1.1"

int main(void)
{
    BACNET_ADDRESS src;
    uint8_t rx_buffer[1500];
    uint16_t pdu_len;
    BACNET_CHARACTER_STRING name_string;
    BACNET_IP_ADDRESS addr;
    BACNET_IP_ADDRESS netmask;
    BACNET_IP_ADDRESS broadcast;

    LOG_INF("=== Démarrage serveur BACnet ===");

    /* ========================================
     * ÉTAPE 1 : Configuration IP statique
     * ======================================== */
    addr.address[0] = 192;
    addr.address[1] = 168;
    addr.address[2] = 1;
    addr.address[3] = 100;
    addr.port = 47808;

    // ⚠️ IMPORTANT : Passer le NETMASK, pas le broadcast
    netmask.address[0] = 255;
    netmask.address[1] = 255;
    netmask.address[2] = 255;
    netmask.address[3] = 0;  // C'est le NETMASK pour la config réseau

    bip_set_addr(&addr);
    bip_set_broadcast_addr(&netmask);  // Temporairement utilisé comme netmask

    /* ========================================
     * ÉTAPE 2 : Initialisation Device BACnet
     * ======================================== */
    Device_Set_Object_Instance_Number(1234);
    characterstring_init_ansi(&name_string, "ESP32-S3-BACNET");
    Device_Set_Object_Name(&name_string);
    Device_Init(NULL);

    /* ========================================
     * ÉTAPE 3 : Initialisation Datalink
     * ======================================== */
    if (!datalink_init(NULL)) {
        LOG_ERR("❌ Erreur datalink_init");
        return -1;
    }

    /* ========================================
     * ÉTAPE 4 : FIX - Recalculer l'adresse broadcast RÉELLE
     * ======================================== */
    for (int i = 0; i < 4; i++) {
        broadcast.address[i] = addr.address[i] | ~netmask.address[i];
    }
    broadcast.port = 47808;

    // 🔧 Corriger l'adresse broadcast dans le stack BACnet
    bip_set_broadcast_addr(&broadcast);

    LOG_INF("✅ Adresses corrigées :");
    LOG_INF("   Unicast:   %d.%d.%d.%d:%d",
            addr.address[0], addr.address[1], 
            addr.address[2], addr.address[3], addr.port);
    LOG_INF("   Netmask:   %d.%d.%d.%d",
            netmask.address[0], netmask.address[1], 
            netmask.address[2], netmask.address[3]);
    LOG_INF("   Broadcast: %d.%d.%d.%d:%d",
            broadcast.address[0], broadcast.address[1], 
            broadcast.address[2], broadcast.address[3], broadcast.port);

    /* ========================================
     * ÉTAPE 5 : Configuration Gateway
     * ======================================== */
    struct net_if *iface = net_if_get_default();
    struct in_addr gw;
    net_addr_pton(AF_INET, STATIC_GW, &gw);
    net_if_ipv4_set_gw(iface, &gw);

    /* ========================================
     * ÉTAPE 6 : Enregistrement Handler Who-Is
     * ======================================== */
    apdu_set_unconfirmed_handler(SERVICE_UNCONFIRMED_WHO_IS, handler_who_is);

    LOG_INF("✅ Serveur BACnet opérationnel - Device ID: 1234");

    /* ========================================
     * BOUCLE PRINCIPALE
     * ======================================== */
    while (1) {
        pdu_len = datalink_receive(&src, rx_buffer, sizeof(rx_buffer), 100);
        if (pdu_len > 0) {
            LOG_INF("📥 Paquet BACnet reçu (%u octets)", pdu_len);
            npdu_handler(&src, rx_buffer, pdu_len);
        }
        k_msleep(10);
    }

    return 0;
}