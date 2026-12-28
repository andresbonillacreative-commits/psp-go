#include "net_info.h"
#include <pspkernel.h>
#include <pspnet.h>
#include <pspnet_apctl.h>
#include <psputility_netmodules.h>
#include <pspwlan.h>
#include <stdio.h>
#include <string.h>

static int g_net_inited = 0;

static int ensure_net_inited(void) {
    if (g_net_inited) return 0;

    sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON);
    sceUtilityLoadNetModule(PSP_NET_MODULE_INET);

    if (sceNetInit(128 * 1024, 42, 4 * 1024, 42, 4 * 1024) < 0) {
        return -1;
    }
    if (sceNetApctlInit(0x8000, 48) < 0) {
        return -1;
    }
    g_net_inited = 1;
    return 0;
}

void net_refresh_status(NetStatus *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));

    st->wlan_switch_on = (sceWlanGetSwitchState() != 0);

    unsigned char mac[8];
    memset(mac, 0, sizeof(mac));
    if (sceWlanGetEtherAddr(mac) >= 0) {
        snprintf(st->mac_addr, sizeof(st->mac_addr), "%02X:%02X:%02X:%02X:%02X:%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    } else {
        snprintf(st->mac_addr, sizeof(st->mac_addr), "No disponible");
    }

    snprintf(st->ip_addr, sizeof(st->ip_addr), "Sin asignar");

    if (g_net_inited) {
        int state = 0;
        if (sceNetApctlGetState(&state) >= 0) {
            st->apctl_state = state;
            if (state == PSP_NET_APCTL_STATE_GOT_IP) {
                union SceNetApctlInfo info;
                memset(&info, 0, sizeof(info));
                if (sceNetApctlGetInfo(PSP_NET_APCTL_INFO_IP, &info) >= 0) {
                    strncpy(st->ip_addr, info.ip, sizeof(st->ip_addr) - 1);
                    st->connected = 1;
                }
            }
        }
    }

    if (!st->wlan_switch_on) {
        snprintf(st->status_text, sizeof(st->status_text), "Interruptor WLAN APAGADO (activalo en el lateral)");
    } else if (st->connected) {
        snprintf(st->status_text, sizeof(st->status_text), "Conectado | IP: %s", st->ip_addr);
    } else {
        snprintf(st->status_text, sizeof(st->status_text), "WLAN ENCENDIDO | Sin conexion activa");
    }
}

int net_connect_profile(int profile_id, NetStatus *st) {
    net_refresh_status(st);
    if (!st->wlan_switch_on) {
        snprintf(st->status_text, sizeof(st->status_text), "Activa primero el interruptor WLAN de la PSP Go");
        return -1;
    }
    if (ensure_net_inited() < 0) {
        snprintf(st->status_text, sizeof(st->status_text), "No se pudo inicializar el subsistema de red");
        return -1;
    }

    int rc = sceNetApctlConnect(profile_id);
    if (rc < 0) {
        snprintf(st->status_text, sizeof(st->status_text), "Error al conectar perfil %d (0x%08X)", profile_id, (unsigned int)rc);
        return rc;
    }

    /* Espera acotada (~8 segundos max) para no colgar la interfaz */
    for (int i = 0; i < 80; i++) {
        int state = 0;
        if (sceNetApctlGetState(&state) < 0) break;
        if (state == PSP_NET_APCTL_STATE_GOT_IP) {
            net_refresh_status(st);
            return 0;
        }
        if (state == PSP_NET_APCTL_STATE_DISCONNECTED && i > 10) {
            break;
        }
        sceKernelDelayThread(100000);
    }

    net_refresh_status(st);
    if (!st->connected) {
        snprintf(st->status_text, sizeof(st->status_text), "Sin respuesta del AP (verifica perfil Wi-Fi 1 en XMB)");
        return -1;
    }
    return 0;
}

void net_disconnect(NetStatus *st) {
    if (g_net_inited) {
        sceNetApctlDisconnect();
    }
    net_refresh_status(st);
    snprintf(st->status_text, sizeof(st->status_text), "Wi-Fi desconectado");
}
