#include "network_settings.h"
#include "wifi.h"
#include "cloud_update.h"
#include "brand.h"
#include "usb_printer.h"
#include "nvs.h"
#include "local_config.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "cJSON.h"
#include <stdio.h>
#include <string.h>
#include "lwip/sockets.h"
#include <stdlib.h>
static esp_timer_handle_t restart_timer;
static void restart_idle(void *ctx) {
    if(usb_printer_job_active()||cloud_update_busy()||wifi_setup_pending()) { esp_timer_start_once(restart_timer,3000000); return; }
    esp_restart();
}
void network_settings_load(network_config_t *c) {
    memset(c,0,sizeof(*c)); nvs_handle_t h; bool saved=false;
    if(nvs_open("print_net",NVS_READONLY,&h)==ESP_OK) {
        size_t n=sizeof(*c); saved=nvs_get_blob(h,"v1",c,&n)==ESP_OK && n==sizeof(*c); if(!saved) memset(c,0,sizeof(*c));
        nvs_close(h);
    }
    // nothing saved yet (fresh flash): the build's default static address from .env, if any
    if(!saved && STATIC_IP[0] && !network_config_parse(c,STATIC_IP,STATIC_MASK,STATIC_GW,STATIC_DNS)) memset(c,0,sizeof(*c));
}
esp_err_t network_settings_save(const network_config_t *c) {
    nvs_handle_t h; esp_err_t e=nvs_open("print_net",NVS_READWRITE,&h);
    if(e==ESP_OK) { e=nvs_set_blob(h,"v1",c,sizeof(*c)); if(e==ESP_OK)e=nvs_commit(h); nvs_close(h); } return e;
}
esp_err_t network_settings_reset(void) { network_config_t c={0}; return network_settings_save(&c); }
static const char page[]=
"<!doctype html><html lang=vi><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>AirPrint ESP · Địa chỉ IP</title>"
"<style>*{box-sizing:border-box}html{color-scheme:dark}body{font:14.5px/1.6 -apple-system,BlinkMacSystemFont,'Segoe UI Variable','Segoe UI',Inter,Roboto,sans-serif;margin:0;min-height:100vh;background:radial-gradient(ellipse 70% 48% at 18% -6%,rgba(56,189,248,.16),transparent 60%),radial-gradient(ellipse 58% 44% at 88% 4%,rgba(129,140,248,.15),transparent 55%),#070b14;color:#f1f5f9}.bar{padding:14px 16px 4px}.bar-in{max-width:680px;margin:0 auto;display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;padding:10px 14px;border-radius:16px;background:rgba(15,23,42,.78);border:1px solid rgba(148,163,184,.18);backdrop-filter:blur(16px)}.brand{font:800 14px/1 inherit;background:linear-gradient(135deg,#38bdf8,#818cf8);-webkit-background-clip:text;color:transparent}.nav{display:flex;gap:6px;flex-wrap:wrap}.nav a{padding:6px 12px;border-radius:9px;background:rgba(30,41,59,.72);border:1px solid rgba(148,163,184,.16);color:#cbd5e1;text-decoration:none;font-size:12.5px;font-weight:600}.nav a:hover{border-color:rgba(56,189,248,.48);color:#fff}.wrap{max-width:680px;margin:0 auto;padding:22px 16px 36px}.badge{display:inline-block;padding:4px 10px;border-radius:999px;background:rgba(56,189,248,.14);border:1px solid rgba(56,189,248,.28);color:#38bdf8;font-size:11px;font-weight:700;letter-spacing:.06em}h1{font-size:28px;letter-spacing:-.03em;margin:10px 0 12px;background:linear-gradient(90deg,#fff,#bae6fd);-webkit-background-clip:text;color:transparent}p{color:#94a3b8;margin:8px 0 12px}.card{background:rgba(15,23,42,.74);border:1px solid rgba(148,163,184,.16);border-radius:18px;padding:22px;box-shadow:0 12px 34px -10px rgba(0,0,0,.55);backdrop-filter:blur(16px)}#current{font:700 14.5px/1.4 ui-monospace,Consolas,monospace;color:#7dd3fc;padding:11px 14px;border-radius:11px;background:rgba(2,6,23,.68);border:1px solid rgba(148,163,184,.14)}label{display:block;font-size:12px;font-weight:700;text-transform:uppercase;letter-spacing:.06em;color:#94a3b8;margin:14px 0}select,button{font:inherit;min-height:44px;padding:10px 12px;width:100%;border:1px solid rgba(148,163,184,.26);border-radius:11px;background:rgba(2,6,23,.68);color:#f1f5f9;margin-top:6px;text-transform:none;letter-spacing:0}select:focus{outline:none;border-color:#38bdf8;box-shadow:0 0 0 3px rgba(56,189,248,.18)}button{background:linear-gradient(135deg,#06b6d4,#6366f1);border-color:rgba(56,189,248,.35);color:#fff;font-weight:600;cursor:pointer;margin-top:12px;box-shadow:0 8px 24px -6px rgba(6,182,212,.5)}button:hover:not(:disabled){filter:brightness(1.08)}button:disabled{opacity:.42;cursor:wait;box-shadow:none}a{color:#38bdf8;font-weight:600}#status:empty{display:none}#status{margin-top:14px;padding:13px 15px;border-radius:12px;background:rgba(56,189,248,.12);border:1px solid rgba(56,189,248,.35);color:#bae6fd;font-weight:600}</style>"
"<div class=bar><div class=bar-in><span class=brand>AIRPRINT ESP</span><nav class=nav><a href='/'>← Máy in</a><a href='/setup'>Đổi Wi-Fi</a><a href='/update'>OTA</a><a href='/diagnostics'>Nhật ký</a></nav></div></div>\n"
"<div class=wrap><span class=badge>MẠNG NỘI BỘ · LAN IP</span><h1>Cấu hình địa chỉ IP</h1>\n"
"<div class=card><p id=current>Đang đọc địa chỉ IP…</p>\n"
"<form id=form>\n"
"<label>Chế độ cấp IP<select id=mode disabled><option value=dhcp>IP động (DHCP)</option><option value=static>IP tĩnh — giữ IP hiện tại</option></select></label>\n"
"<p id=preview></p>\n"
"<button id=save disabled>Lưu chế độ IP</button>\n"
"</form>\n"
"<p id=status role=status></p></div></div>\n"
"<script>\n"
"const $=id=>document.getElementById(id);\n"
"let current='', loaded=false, saving=false;\n"
"function render(){\n"
"  const fixed=$('mode').value==='static';\n"
"  $('preview').textContent=fixed\n"
"    ? (current ? 'ESP sẽ giữ IP '+current+' làm IP tĩnh.' : 'ESP chưa nhận IP từ router.')\n"
"    : 'Router sẽ tự cấp IP cho ESP.';\n"
"  $('save').disabled=!loaded||saving||(fixed&&!current);\n"
"}\n"
"$('mode').onchange=render;\n"
"fetch('/api/network',{cache:'no-store'}).then(async r=>{\n"
"  if(!r.ok)throw Error('Không đọc được cấu hình IP.');\n"
"  const config=await r.json();\n"
"  current=config.current;\n"
"  $('current').textContent=current?'IP đang dùng: '+current:'ESP chưa có địa chỉ IP.';\n"
"  $('mode').value=config.mode;\n"
"  $('mode').disabled=false;\n"
"  loaded=true;\n"
"  render();\n"
"}).catch(e=>$('status').textContent=e.message);\n"
"$('form').onsubmit=async e=>{\n"
"  e.preventDefault();\n"
"  if($('save').disabled)return;\n"
"  saving=true;\n"
"  render();\n"
"  $('status').textContent='Đang lưu…';\n"
"  try{\n"
"    const r=await fetch('/api/network',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({mode:$('mode').value})});\n"
"    const config=await r.json();\n"
"    if(!r.ok)throw Error(config.message);\n"
"    $('status').textContent=config.message;\n"
"    if(config.url){\n"
"      const link=document.createElement('a');\n"
"      link.href=config.url;\n"
"      link.textContent=' Mở trang in';\n"
"      $('status').append(link);\n"
"    }\n"
"  }catch(e){\n"
"    $('status').textContent=e.message;\n"
"    saving=false;\n"
"    render();\n"
"  }\n"
"};\n"
"</script></html>\n";
static void response(airprint_http_t *h,const char *status,const char *message,const char *url) {
    cJSON *j=cJSON_CreateObject(); if(!j){airprint_http_send(h,"500 Internal Server Error","text/plain","No memory",9);return;}
    cJSON_AddStringToObject(j,"message",message);if(url)cJSON_AddStringToObject(j,"url",url);
    char *s=cJSON_PrintUnformatted(j);if(s)airprint_http_send_ex(h,status,"application/json","Cache-Control: no-store\r\n",s,strlen(s));
    free(s);cJSON_Delete(j);
}
static const char *value(cJSON *j,const char *key) { cJSON *v=cJSON_GetObjectItemCaseSensitive(j,key);return cJSON_IsString(v)?v->valuestring:NULL; }
bool network_settings_http(airprint_http_t *h,const char *method,const char *path) {
    if (!strcmp(path,"/api/wifi-signal")) {
        if (strcmp(method,"GET")) { response(h,"405 Method Not Allowed","Chỉ hỗ trợ GET.",NULL); return true; }
        bool connected = wifi_connected();
        int rssi = connected ? wifi_rssi() : 0;
        char ssid[36] = "";
        if (connected) wifi_get_ssid(ssid, sizeof(ssid));
        cJSON *j = cJSON_CreateObject();
        if (!j) { airprint_http_send(h,"500 Internal Server Error","text/plain","No memory",9); return true; }
        cJSON_AddBoolToObject(j, "connected", connected);
        cJSON_AddNumberToObject(j, "rssi", rssi);
        cJSON_AddStringToObject(j, "ssid", ssid);
        char *s = cJSON_PrintUnformatted(j);
        if (s) airprint_http_send_ex(h,"200 OK","application/json","Cache-Control: no-store\r\n",s,strlen(s));
        else airprint_http_send(h,"500 Internal Server Error","text/plain","No memory",9);
        free(s); cJSON_Delete(j);
        return true;
    }
    bool html=!strcmp(path,"/network");if(!html&&strcmp(path,"/api/network"))return false;
    if(html&&!strcmp(method,"GET")){airprint_http_send(h,"200 OK","text/html; charset=utf-8",page,sizeof(page)-1);return true;}
    if(!html&&!strcmp(method,"GET")) {
        network_config_t c;network_settings_load(&c);char ip[24]="",mask[24]="255.255.255.0",gw[24]="",dns[24]="1.1.1.1",current[24];
        wifi_get_ip(current,sizeof(current));
        if(c.enabled){inet_ntop(AF_INET,&c.ip,ip,sizeof(ip));inet_ntop(AF_INET,&c.mask,mask,sizeof(mask));inet_ntop(AF_INET,&c.gateway,gw,sizeof(gw));inet_ntop(AF_INET,&c.dns,dns,sizeof(dns));}
        else { snprintf(ip,sizeof(ip),"%s",current);wifi_get_network(mask,sizeof(mask),gw,sizeof(gw)); }
        char body[320];int n=snprintf(body,sizeof(body),"{\"mode\":\"%s\",\"ip\":\"%s\",\"mask\":\"%s\",\"gateway\":\"%s\",\"dns\":\"%s\",\"current\":\"%s\"}",c.enabled?"static":"dhcp",ip,mask,gw,dns,current);
        airprint_http_send_ex(h,"200 OK","application/json","Cache-Control: no-store\r\n",body,n);return true;
    }
    if(html||strcmp(method,"POST")){response(h,"405 Method Not Allowed","Chỉ hỗ trợ GET/POST.",NULL);return true;}
    if(usb_printer_job_active()||cloud_update_busy()||wifi_setup_pending()){response(h,"409 Conflict","Đang in. Hãy lưu cài đặt sau khi in xong.",NULL);return true;}
    char body[513];int n=airprint_http_read_body(h,body,512);if(n<=0||n>=512){response(h,"400 Bad Request","Dữ liệu quá dài hoặc trống.",NULL);return true;}body[n]=0;
    cJSON *j=cJSON_ParseWithLength(body,n);const char *mode=value(j,"mode");network_config_t c={0};
    bool fixed=mode&&!strcmp(mode,"static");
    bool valid=fixed||(mode&&!strcmp(mode,"dhcp"));
    cJSON_Delete(j);
    if(!valid){response(h,"400 Bad Request","Hãy chọn IP động hoặc IP tĩnh.",NULL);return true;}
    if(fixed&&!wifi_current_ipv4_config(&c)){
        response(h,"409 Conflict","ESP chưa có cấu hình IP hợp lệ từ Wi-Fi. Kết nối lại rồi thử lưu IP tĩnh.",NULL);
        return true;
    }
    if(!restart_timer){const esp_timer_create_args_t a={.callback=restart_idle,.name="net_restart"};if(esp_timer_create(&a,&restart_timer)!=ESP_OK){response(h,"500 Internal Server Error","Không tạo được lịch khởi động lại.",NULL);return true;}}
    if(network_settings_save(&c)!=ESP_OK){response(h,"500 Internal Server Error","Không lưu được cấu hình.",NULL);return true;}
    char address[24],url[64];inet_ntop(AF_INET,&c.ip,address,sizeof(address));snprintf(url,sizeof(url),"http://%s/",address);
    response(h,"200 OK",c.enabled?"Đã lưu địa chỉ đang dùng làm IP tĩnh. ESP sẽ khởi động lại sau vài giây.":"Đã lưu DHCP. Sau khi khởi động lại, xem IP trên router hoặc kết nối USB để biết địa chỉ mới.",c.enabled?url:NULL);
    esp_timer_stop(restart_timer);esp_timer_start_once(restart_timer,3000000);return true;
}
