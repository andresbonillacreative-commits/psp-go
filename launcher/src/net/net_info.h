#ifndef LAUNCHER_NET_INFO_H
#define LAUNCHER_NET_INFO_H

typedef struct {
    int  wlan_switch_on;
    int  connected;
    int  apctl_state;
    char mac_addr[24];
    char ip_addr[24];
    char status_text[96];
} NetStatus;

void net_refresh_status(NetStatus *st);
int  net_connect_profile(int profile_id, NetStatus *st);
void net_disconnect(NetStatus *st);

#endif /* LAUNCHER_NET_INFO_H */
