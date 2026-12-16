<script lang="ts">
  import { onDestroy } from 'svelte';
  import Wifi from '@lucide/svelte/icons/wifi';
  import Network from '@lucide/svelte/icons/network';
  import CloudDownload from '@lucide/svelte/icons/cloud-download';
  import Terminal from '@lucide/svelte/icons/terminal';
  import RefreshCw from '@lucide/svelte/icons/refresh-cw';
  import Download from '@lucide/svelte/icons/download';
  import LoaderCircle from '@lucide/svelte/icons/loader-circle';
  import Trash2 from '@lucide/svelte/icons/trash-2';
  import Power from '@lucide/svelte/icons/power';
  import Send from '@lucide/svelte/icons/send';
  import Link from '@lucide/svelte/icons/link';
  import Pencil from '@lucide/svelte/icons/pencil';
  import Plus from '@lucide/svelte/icons/plus';
  import Unlink from '@lucide/svelte/icons/unlink';
  import { i18n, t } from '../lib/i18n.svelte';
  import { toast } from '../lib/ui.svelte';

  export type SystemTab = 'setup' | 'network' | 'wol' | 'update' | 'diagnostics';
  let { tab }: { tab: SystemTab } = $props();

  // --- Wi-Fi Setup state ---
  let wifiStatus = $state<{ connected: boolean; ap: boolean; busy: boolean; pending: boolean; ip: string; ap_name: string } | null>(null);
  let networks = $state<{ ssid: string; rssi: number; channel: number }[]>([]);
  let scanningWifi = $state(false);
  let ssid = $state('');
  let password = $state('');
  let savingWifi = $state(false);
  let wifiMsg = $state('');
  let wifiResultUrl = $state('');

  // --- Network IP state ---
  let netData = $state<{ mode: 'dhcp' | 'static'; ip: string; mask: string; gateway: string; dns: string; current: string } | null>(null);
  let netMode = $state<'dhcp' | 'static'>('dhcp');
  let savingNet = $state(false);
  let netMsg = $state('');

  // --- OTA Update state ---
  let ota = $state<{
    current: string;
    latest: string;
    profile: string;
    model: string;
    auto: boolean;
    state: string;
    message: string;
    notes: string;
    busy: boolean;
    progress: number;
    available: boolean;
  } | null>(null);
  let otaWorking = $state(false);

  // --- Diagnostics Logs state ---
  let logText = $state('');
  let logStatus = $state('');
  let logAuto = $state(true);
  let logBusy = $state(false);


  // --- Wake-on-LAN / Telegram state ---
  type WolPc = { name: string; mac: string; ip: string; online: boolean | null };
  type WolState = {
    pcs: WolPc[];
    pc_max: number;
    token_set: boolean;
    chat_id: string;
    pending_chat: string;
    bot_on: boolean;
    bot_state: 'off' | 'connecting' | 'ok' | 'error';
    bot_error: string;
    bot_name: string;
  };
  const L = (vi: string, en: string) => (i18n.lang === 'en' ? en : vi);
  let wol = $state<WolState | null>(null);
  // the computer being added (old: '') or edited; null: form closed
  let pcForm = $state<{ old: string; name: string; mac: string; ip: string } | null>(null);
  let wolToken = $state('');
  let wolBotOn = $state(true);
  let wolBusy = $state(false);
  let wolEdited = false;

  async function loadWol() {
    try {
      const r = await fetch('/api/wol', { cache: 'no-store' });
      if (!r.ok) return;
      const j = (await r.json()) as WolState;
      wol = j;
      if (!wolEdited) {
        wolBotOn = j.bot_on || !j.token_set;
      }
    } catch {
      /* offline */
    }
  }

  async function wolPost(body: Record<string, unknown>): Promise<boolean> {
    if (wolBusy) return false;
    wolBusy = true;
    try {
      const r = await fetch('/api/wol', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(body),
      });
      const j = await r.json().catch(() => ({}));
      if (!r.ok) throw new Error(j.error || j.message || `HTTP ${r.status}`);
      toast(j.message || 'OK', 'ok');
      return true;
    } catch (e) {
      toast((e as Error).message, 'error');
      return false;
    } finally {
      wolBusy = false;
      void loadWol();
    }
  }

  async function saveWol(e: Event) {
    e.preventDefault();
    const body: Record<string, unknown> = { action: 'save', bot_on: wolBotOn };
    if (wolToken.trim()) body.token = wolToken.trim();
    if (await wolPost(body)) {
      wolToken = '';
      wolEdited = false;
    }
  }

  async function savePc(e: Event) {
    e.preventDefault();
    if (!pcForm) return;
    const ok = await wolPost({
      action: 'pc_save',
      old_mac: pcForm.old,
      name: pcForm.name.trim(),
      mac: pcForm.mac.trim(),
      ip: pcForm.ip.trim(),
    });
    if (ok) pcForm = null;
  }

  async function deletePc(pc: WolPc) {
    if (!confirm(L(`Xoá "${pc.name}" khỏi danh sách?`, `Remove "${pc.name}" from the list?`))) return;
    if ((await wolPost({ action: 'pc_delete', mac: pc.mac })) && pcForm?.old === pc.mac) pcForm = null;
  }

  const pcStateText = (pc: WolPc) =>
    !pc.ip
      ? L('Chưa nhập IP', 'No IP')
      : pc.online === null
        ? L('Đang kiểm tra…', 'Checking…')
        : pc.online
          ? L('Đang bật', 'On')
          : L('Đang tắt', 'Off');

  const botStateText = (s: WolState) =>
    s.bot_state === 'ok'
      ? L('Bot đang chạy', 'Bot running') + (s.bot_name ? ' · ' + s.bot_name : '')
      : s.bot_state === 'connecting'
        ? L('Đang kết nối…', 'Connecting…')
        : s.bot_state === 'error'
          ? L('Lỗi: ', 'Error: ') + s.bot_error
          : L('Bot đang tắt', 'Bot off');

  let timer: ReturnType<typeof setInterval> | null = null;

  function stopTimer() {
    if (timer) {
      clearInterval(timer);
      timer = null;
    }
  }

  async function loadWifiStatus() {
    try {
      const r = await fetch('/api/setup/status', { cache: 'no-store' });
      if (r.ok) wifiStatus = await r.json();
    } catch {
      /* offline */
    }
  }

  async function scanWifi() {
    if (scanningWifi) return;
    scanningWifi = true;
    wifiMsg = '';
    try {
      const r = await fetch('/api/setup/scan', { cache: 'no-store' });
      const j = await r.json();
      if (!r.ok) throw new Error(j.message || `HTTP ${r.status}`);
      networks = Array.isArray(j.networks) ? j.networks : [];
    } catch (e) {
      wifiMsg = (e as Error).message;
      toast(wifiMsg, 'error');
    } finally {
      scanningWifi = false;
    }
  }

  async function submitWifi(e: Event) {
    e.preventDefault();
    if (!ssid.trim() || savingWifi) return;
    savingWifi = true;
    wifiMsg = '';
    wifiResultUrl = '';
    try {
      const r = await fetch('/api/setup', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ ssid: ssid.trim(), password, mode: 'dhcp' }),
      });
      const j = await r.json();
      if (!r.ok) throw new Error(j.message || `HTTP ${r.status}`);
      wifiMsg = j.message || 'Connecting…';
      password = '';
      toast(wifiMsg, 'ok');
    } catch (e) {
      wifiMsg = (e as Error).message;
      toast(wifiMsg, 'error');
    } finally {
      savingWifi = false;
    }
  }

  async function handoverWifi() {
    if (!confirm(t('sysWifiHandoverConfirm'))) return;
    try {
      const r = await fetch('/api/setup/handover', { method: 'POST' });
      const j = await r.json();
      if (!r.ok) throw new Error(j.message || `HTTP ${r.status}`);
      toast(j.message || 'OK', 'ok');
      wifiMsg = j.message || '';
    } catch (e) {
      toast((e as Error).message, 'error');
    }
  }

  async function loadNetwork() {
    try {
      const r = await fetch('/api/network', { cache: 'no-store' });
      if (r.ok) {
        const j = await r.json();
        netData = j;
        netMode = j.mode === 'static' ? 'static' : 'dhcp';
      }
    } catch {
      /* offline */
    }
  }

  async function saveNetwork(e: Event) {
    e.preventDefault();
    if (savingNet) return;
    savingNet = true;
    netMsg = '';
    try {
      const r = await fetch('/api/network', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ mode: netMode }),
      });
      const j = await r.json();
      if (!r.ok) throw new Error(j.message || `HTTP ${r.status}`);
      netMsg = j.message || 'Saved';
      toast(netMsg, 'ok');
    } catch (e) {
      netMsg = (e as Error).message;
      toast(netMsg, 'error');
    } finally {
      savingNet = false;
    }
  }

  async function loadOta() {
    try {
      const r = await fetch('/api/update', { cache: 'no-store' });
      if (r.ok) ota = await r.json();
    } catch {
      /* offline */
    }
  }

  async function otaAction(payload: Record<string, unknown>) {
    if (otaWorking) return;
    otaWorking = true;
    try {
      const r = await fetch('/api/update', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload),
      });
      const j = await r.json();
      if (!r.ok) throw new Error(j.message || `HTTP ${r.status}`);
      toast(j.message || 'OK', 'ok');
      await loadOta();
    } catch (e) {
      toast((e as Error).message, 'error');
    } finally {
      otaWorking = false;
    }
  }

  async function loadLogs() {
    if (logBusy) return;
    logBusy = true;
    try {
      const r = await fetch('/diagnostics.txt', { cache: 'no-store' });
      if (!r.ok) throw new Error(`HTTP ${r.status}`);
      logText = await r.text();
      logStatus = t('sysLogsUpdated', {
        time: new Date().toLocaleTimeString(i18n.lang === 'en' ? 'en-US' : 'vi-VN'),
      });
    } catch (e) {
      logStatus = t('sysLogsErr', { err: (e as Error).message });
    } finally {
      logBusy = false;
    }
  }

  $effect(() => {
    stopTimer();
    const cur = tab;
    if (cur === 'setup') {
      void loadWifiStatus().then(() => {
        if (!networks.length) void scanWifi();
      });
      timer = setInterval(() => void loadWifiStatus(), 4000);
    } else if (cur === 'network') {
      void loadNetwork();
    } else if (cur === 'wol') {
      wolEdited = false;
      void loadWol();
      timer = setInterval(() => void loadWol(), 5000);
    } else if (cur === 'update') {
      void loadOta();
      timer = setInterval(() => void loadOta(), 2500);
    } else if (cur === 'diagnostics') {
      void loadLogs();
      timer = setInterval(() => {
        if (logAuto) void loadLogs();
      }, 3000);
    }
  });

  onDestroy(stopTimer);
</script>

{#if tab === 'setup'}
  <div class="sys-wrap">
    <div class="sys-head">
      <span class="kicker mono">{t('sysWifiKicker')}</span>
      <h1><Wifi size={22} /> {t('sysWifiTitle')}</h1>
      <p class="muted small">{t('sysWifiDesc')}</p>
    </div>

    {#if wifiStatus}
      <div class="card card-pad info-strip">
        <span class="pill {wifiStatus.connected ? 'ok' : 'warn'}">
          <span class="dot"></span>
          {wifiStatus.connected
            ? t('sysWifiStatusConnected', { ip: wifiStatus.ip || '…' })
            : t('sysWifiStatusAp', { ap: wifiStatus.ap_name || 'AirPrint-ESP' })}
        </span>
      </div>
    {/if}

    <form class="card card-pad form-grid" onsubmit={submitWifi}>
      <div class="row wrap">
        <button class="btn" type="button" onclick={scanWifi} disabled={scanningWifi || wifiStatus?.busy}>
          {#if scanningWifi}<LoaderCircle size={16} class="spin" />{:else}<RefreshCw size={16} />{/if}
          {scanningWifi ? t('sysWifiScanning') : t('sysWifiScan')}
        </button>
      </div>

      {#if networks.length}
        <label class="field">
          <span class="label">{t('sysWifiPick')}</span>
          <select
            class="input"
            onchange={(e) => {
              const v = (e.currentTarget as HTMLSelectElement).value;
              if (v) ssid = v;
            }}
          >
            <option value="">{t('sysWifiPickPlaceholder')}</option>
            {#each networks as n (n.ssid)}
              <option value={n.ssid}>{n.ssid} ({n.rssi} dBm · ch {n.channel})</option>
            {/each}
          </select>
        </label>
      {/if}

      <label class="field">
        <span class="label">{t('sysWifiSsid')}</span>
        <input class="input" bind:value={ssid} maxlength="32" autocomplete="off" required />
      </label>

      <label class="field">
        <span class="label">{t('sysWifiPass')}</span>
        <input class="input" type="password" bind:value={password} maxlength="63" autocomplete="new-password" />
      </label>

      {#if wifiMsg}
        <p class="status-box small">{wifiMsg}</p>
      {/if}
      {#if wifiResultUrl}
        <p class="small"><a href={wifiResultUrl}>{wifiResultUrl}</a></p>
      {/if}

      <div>
        <button class="btn primary" type="submit" disabled={savingWifi || !ssid.trim() || wifiStatus?.busy}>
          {#if savingWifi}<LoaderCircle size={16} class="spin" />{/if}
          {t('sysWifiSave')}
        </button>
      </div>
    </form>

    <details class="card card-pad danger-card">
      <summary>{t('sysWifiHandoverTitle')}</summary>
      <p class="muted small" style="margin:8px 0 12px">{t('sysWifiHandoverDesc')}</p>
      <button class="btn danger" type="button" onclick={handoverWifi}>
        <Trash2 size={15} /> {t('sysWifiHandoverBtn')}
      </button>
    </details>
  </div>
{:else if tab === 'network'}
  <div class="sys-wrap">
    <div class="sys-head">
      <span class="kicker mono">{t('sysNetKicker')}</span>
      <h1><Network size={22} /> {t('sysNetTitle')}</h1>
      <p class="muted small">{t('sysNetDesc')}</p>
    </div>

    <form class="card card-pad form-grid" onsubmit={saveNetwork}>
      {#if netData}
        <div class="kv-grid">
          <div class="kv"><span class="muted small">{t('sysNetCurIp')}</span><b class="mono">{netData.current || '—'}</b></div>
          <div class="kv"><span class="muted small">Subnet Mask</span><b class="mono">{netData.mask || '—'}</b></div>
          <div class="kv"><span class="muted small">Gateway</span><b class="mono">{netData.gateway || '—'}</b></div>
          <div class="kv"><span class="muted small">DNS</span><b class="mono">{netData.dns || '—'}</b></div>
        </div>
      {/if}

      <label class="field">
        <span class="label">{t('sysNetMode')}</span>
        <select class="input" bind:value={netMode}>
          <option value="dhcp">{t('sysNetDhcp')}</option>
          <option value="static">{t('sysNetStatic')}</option>
        </select>
      </label>

      {#if netMsg}
        <p class="status-box small">{netMsg}</p>
      {/if}

      <div>
        <button class="btn primary" type="submit" disabled={savingNet || (netMode === 'static' && !netData?.current)}>
          {#if savingNet}<LoaderCircle size={16} class="spin" />{/if}
          {t('sysNetSave')}
        </button>
      </div>
    </form>
  </div>
{:else if tab === 'wol'}
  <div class="sys-wrap">
    <div class="sys-head">
      <span class="kicker mono">WAKE-ON-LAN · TELEGRAM</span>
      <h1><Power size={22} /> {L('Bật máy tính từ xa', 'Wake the computer remotely')}</h1>
      <p class="muted small">
        {L(
          'ESP32 gửi gói Wake-on-LAN để bật máy tính trong mạng nhà. Ở ngoài: nhắn /list cho bot Telegram rồi bấm nút của máy cần bật.',
          'The ESP32 sends a Wake-on-LAN packet to computers on the home network. Away from home: send /list to the Telegram bot and press the button of a computer.',
        )}
      </p>
    </div>

    {#if wol}
      <div class="card card-pad info-strip">
        <span class="pill {wol.bot_state === 'ok' ? 'ok' : 'warn'}"><span class="dot"></span>{botStateText(wol)}</span>
      </div>
    {/if}

    <section class="card card-pad form-grid">
      <span class="label">{L('Danh sách máy tính', 'Computers')}{wol ? ` (${wol.pcs.length}/${wol.pc_max})` : ''}</span>
      {#if wol && !wol.pcs.length}
        <p class="muted small">{L('Chưa có máy nào. Bấm Thêm máy để nhập tên và MAC.', 'No computers yet. Add one with its name and MAC.')}</p>
      {/if}
      {#each wol?.pcs ?? [] as pc (pc.mac)}
        <div class="pc-row">
          <div class="pc-info">
            <b>{pc.name}</b>
            <span class="muted small mono">{pc.mac}{pc.ip ? ' · ' + pc.ip : ''}</span>
          </div>
          <span class="pill {pc.online ? 'ok' : 'warn'}"><span class="dot"></span>{pcStateText(pc)}</span>
          <div class="row">
            <button class="btn primary" type="button" disabled={wolBusy} onclick={() => wolPost({ action: 'wake', mac: pc.mac })}>
              <Power size={16} /> {L('Bật', 'Wake')}
            </button>
            <button
              class="btn"
              type="button"
              aria-label={L('Sửa', 'Edit') + ' ' + pc.name}
              title={L('Sửa', 'Edit')}
              onclick={() => (pcForm = { old: pc.mac, name: pc.name, mac: pc.mac, ip: pc.ip })}
            >
              <Pencil size={15} />
            </button>
            <button class="btn danger" type="button" disabled={wolBusy} aria-label={L('Xoá', 'Remove') + ' ' + pc.name} title={L('Xoá', 'Remove')} onclick={() => deletePc(pc)}>
              <Trash2 size={15} />
            </button>
          </div>
        </div>
      {/each}
      {#if !pcForm}
        <div>
          <button
            class="btn"
            type="button"
            disabled={!wol || wol.pcs.length >= wol.pc_max}
            onclick={() => (pcForm = { old: '', name: '', mac: '', ip: '' })}
          >
            <Plus size={16} /> {L('Thêm máy', 'Add computer')}
          </button>
        </div>
      {/if}
    </section>

    {#if pcForm}
      <form class="card card-pad form-grid" onsubmit={savePc}>
        <span class="label">{pcForm.old ? L('Sửa máy tính', 'Edit computer') : L('Thêm máy tính', 'Add computer')}</span>
        <label class="field">
          <span class="label">{L('Tên máy', 'Name')}</span>
          <input class="input" bind:value={pcForm.name} placeholder={L('Máy kế toán', 'Office PC')} maxlength="30" required autocomplete="off" />
        </label>
        <label class="field">
          <span class="label">{L('MAC máy tính', 'Computer MAC')}</span>
          <input class="input mono" bind:value={pcForm.mac} placeholder="AA:BB:CC:DD:EE:FF" maxlength="17" required autocomplete="off" />
        </label>
        <label class="field">
          <span class="label">{L('IP máy tính (không bắt buộc, để kiểm tra đã bật chưa)', 'Computer IP (optional, to check it is up)')}</span>
          <input class="input mono" bind:value={pcForm.ip} placeholder="192.168.1.10" maxlength="15" autocomplete="off" />
        </label>
        <div class="row">
          <button class="btn primary" type="submit" disabled={wolBusy}>
            {#if wolBusy}<LoaderCircle size={16} class="spin" />{/if}
            {L('Lưu máy', 'Save computer')}
          </button>
          <button class="btn" type="button" onclick={() => (pcForm = null)}>{L('Huỷ', 'Cancel')}</button>
        </div>
      </form>
    {/if}

    <form class="card card-pad form-grid" onsubmit={saveWol} oninput={() => (wolEdited = true)}>
      <label class="field">
        <span class="label">{L('Token bot Telegram', 'Telegram bot token')}</span>
        <input
          class="input mono"
          type="password"
          bind:value={wolToken}
          placeholder={wol?.token_set ? L('Đã lưu — để trống để giữ nguyên', 'Saved — leave empty to keep') : '123456789:AA...'}
          autocomplete="new-password"
        />
      </label>
      <label class="row" style="gap:8px;align-items:center">
        <input type="checkbox" bind:checked={wolBotOn} />
        <span>{L('Bật bot Telegram', 'Enable the Telegram bot')}</span>
      </label>
      <div class="row wrap">
        <button class="btn primary" type="submit" disabled={wolBusy}>
          {#if wolBusy}<LoaderCircle size={16} class="spin" />{/if}
          {L('Lưu', 'Save')}
        </button>
        <button class="btn" type="button" disabled={wolBusy || !wol?.chat_id || !wol?.token_set} onclick={() => wolPost({ action: 'test' })}>
          <Send size={16} /> {L('Gửi tin thử Telegram', 'Send Telegram test')}
        </button>
      </div>
    </form>

    {#if wol?.token_set}
      <div class="card card-pad form-grid">
        <span class="label">{L('Ghép đôi Telegram', 'Telegram pairing')}</span>
        {#if wol.chat_id}
          <p class="small">{L('Đã ghép với chat', 'Paired with chat')} <b class="mono">{wol.chat_id}</b>. {L('Chỉ chat này điều khiển được bot.', 'Only this chat can control the bot.')}</p>
          <div>
            <button class="btn danger" type="button" disabled={wolBusy} onclick={() => wolPost({ action: 'unpair' })}>
              <Unlink size={15} /> {L('Huỷ ghép đôi', 'Unpair')}
            </button>
          </div>
        {:else if wol.pending_chat}
          <p class="small">{L('Có chat vừa nhắn /start:', 'A chat sent /start:')} <b class="mono">{wol.pending_chat}</b>. {L('Nếu đó là bạn, bấm Xác nhận.', 'If that is you, confirm.')}</p>
          <div>
            <button class="btn primary" type="button" disabled={wolBusy} onclick={() => wolPost({ action: 'pair' })}>
              <Link size={15} /> {L('Xác nhận', 'Confirm')}
            </button>
          </div>
        {:else}
          <p class="muted small">
            {L('Mở Telegram, tìm bot', 'Open Telegram, find the bot')} <b>{wol.bot_name || L('của bạn', 'yours')}</b>
            {L('và nhắn /start. Chat ID sẽ hiện ở đây để bạn xác nhận.', 'and send /start. The chat ID shows up here for you to confirm.')}
          </p>
        {/if}
      </div>
    {/if}

    <details class="card card-pad">
      <summary>{L('Hướng dẫn chuẩn bị máy tính và bot', 'How to prepare the computer and the bot')}</summary>
      <ol class="small" style="margin:10px 0 0;padding-left:18px;line-height:1.7">
        <li>{L('Máy tính cắm dây LAN (WiFi thường không hỗ trợ Wake-on-LAN).', 'Wire the computer with Ethernet (Wi-Fi rarely supports Wake-on-LAN).')}</li>
        <li>{L('BIOS: bật Wake on LAN / Power On By PCI-E. Windows: card mạng → Power Management → Allow this device to wake; Advanced → Wake on Magic Packet = Enabled.', 'BIOS: enable Wake on LAN / Power On By PCI-E. Windows: network adapter → Power Management → Allow this device to wake; Advanced → Wake on Magic Packet = Enabled.')}</li>
        <li>{L('Tắt Fast Startup (Control Panel → Power Options → Choose what the power buttons do).', 'Turn off Fast Startup (Control Panel → Power Options → Choose what the power buttons do).')}</li>
        <li>{L('Đặt IP cố định cho máy tính trên router để ESP32 ping được; cho phép ping (ICMP) trong tường lửa Windows.', 'Give the computer a fixed IP on the router so the ESP32 can ping it; allow ping (ICMP) in Windows Firewall.')}</li>
        <li>{L('Tạo bot với @BotFather, dán token vào ô trên, Lưu, rồi nhắn /start cho bot và bấm Xác nhận.', 'Create a bot with @BotFather, paste the token above, Save, then send /start to the bot and confirm.')}</li>
      </ol>
    </details>
  </div>
{:else if tab === 'update'}
  <div class="sys-wrap">
    <div class="sys-head">
      <span class="kicker mono">{t('sysOtaKicker')}</span>
      <h1><CloudDownload size={22} /> {t('sysOtaTitle')}</h1>
      <p class="muted small">{t('sysOtaDesc')}</p>
    </div>

    <section class="card card-pad form-grid">
      {#if ota}
        <div class="kv-grid">
          <div class="kv"><span class="muted small">{t('sysOtaCurVer')}</span><b class="mono">{ota.current}</b></div>
          <div class="kv">
            <span class="muted small">{t('sysOtaLatestVer')}</span>
            <b class="mono">{ota.latest || '—'}</b>
          </div>
          <div class="kv"><span class="muted small">{t('sysOtaProfile')}</span><b class="mono">{ota.profile} / {ota.model}</b></div>
        </div>

        <label class="row check-row">
          <input
            type="checkbox"
            checked={ota.auto}
            disabled={otaWorking}
            onchange={(e) => otaAction({ action: 'auto', enabled: (e.currentTarget as HTMLInputElement).checked })}
          />
          <span class="small">{t('sysOtaAuto')}</span>
        </label>

        {#if ota.busy || ota.progress > 0}
          <div class="bar"><div style:width={`${Math.max(4, ota.progress)}%`}></div></div>
        {/if}

        {#if ota.message}
          <p class="status-box small">{ota.message}</p>
        {/if}
        {#if ota.notes}
          <p class="muted small">{ota.notes}</p>
        {/if}

        <div class="row wrap">
          <button class="btn" type="button" onclick={() => otaAction({ action: 'check' })} disabled={otaWorking || ota.busy}>
            {#if ota.busy}<LoaderCircle size={16} class="spin" />{:else}<RefreshCw size={16} />{/if}
            {t('sysOtaCheck')}
          </button>
          <button
            class="btn primary"
            type="button"
            onclick={() => otaAction({ action: 'install' })}
            disabled={otaWorking || ota.busy || !ota.available}
          >
            <CloudDownload size={16} />
            {ota.available ? t('sysOtaInstall') : t('sysOtaUpToDate')}
          </button>
        </div>
      {:else}
        <p class="muted small">{t('stConnecting')}</p>
      {/if}
    </section>
  </div>
{:else}
  <div class="sys-wrap wide">
    <div class="sys-head">
      <span class="kicker mono">{t('sysLogsKicker')}</span>
      <h1><Terminal size={22} /> {t('sysLogsTitle')}</h1>
      <p class="muted small">{t('sysLogsDesc')}</p>
    </div>

    <section class="card card-pad form-grid">
      <div class="row wrap">
        <button class="btn primary" type="button" onclick={loadLogs} disabled={logBusy}>
          {#if logBusy}<LoaderCircle size={16} class="spin" />{:else}<RefreshCw size={16} />{/if}
          {t('sysLogsRefresh')}
        </button>
        <a class="btn" href="/diagnostics.txt" download="printserver-log.txt">
          <Download size={16} /> {t('sysLogsDownload')}
        </a>
        <a class="btn ghost" href="/diagnostics/coredump" download="printserver-crash.elf">
          <Download size={16} /> {t('sysLogsCrash')}
        </a>
        <span class="grow"></span>
        <label class="row check-row small muted">
          <input type="checkbox" bind:checked={logAuto} />
          <span>{t('sysLogsAuto')}</span>
        </label>
      </div>

      {#if logStatus}
        <div class="small muted mono">{logStatus}</div>
      {/if}

      <pre class="log-pre mono">{logText || '…'}</pre>
    </section>
  </div>
{/if}

<style>
  .sys-wrap {
    max-width: 760px;
    margin: 0 auto;
    display: grid;
    gap: 16px;
  }
  .sys-wrap.wide {
    max-width: 100%;
  }
  .sys-head h1 {
    display: flex;
    align-items: center;
    gap: 10px;
    font-size: clamp(1.35rem, 2.6vw, 1.75rem);
    margin: 2px 0 4px;
    background: linear-gradient(90deg, #fff 0%, #bae6fd 100%);
    background-clip: text;
    -webkit-background-clip: text;
    color: transparent;
  }
  .kicker {
    display: inline-block;
    font-size: 0.7rem;
    font-weight: 700;
    letter-spacing: 0.1em;
    color: var(--accent);
  }
  .form-grid {
    display: grid;
    gap: 14px;
  }
  .info-strip {
    padding: 12px 16px;
  }
  .pc-row {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 10px;
    padding: 10px 12px;
    border-radius: 10px;
    background: rgba(2, 6, 23, 0.55);
    border: 1px solid var(--border);
  }
  .pc-info {
    flex: 1 1 200px;
    min-width: 0;
    display: grid;
    gap: 2px;
    overflow-wrap: anywhere;
  }
  .kv-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(150px, 1fr));
    gap: 10px;
  }
  .kv {
    display: grid;
    gap: 3px;
    padding: 10px 12px;
    border-radius: 10px;
    background: rgba(2, 6, 23, 0.55);
    border: 1px solid var(--border);
  }
  .status-box {
    padding: 11px 13px;
    border-radius: 11px;
    background: rgba(56, 189, 248, 0.12);
    border: 1px solid rgba(56, 189, 248, 0.35);
    color: #bae6fd;
    font-weight: 600;
  }
  .check-row {
    gap: 8px;
    cursor: pointer;
  }
  .check-row input[type='checkbox'] {
    width: 16px;
    height: 16px;
    accent-color: var(--accent);
  }
  .danger-card summary {
    cursor: pointer;
    font-weight: 700;
  }
  .log-pre {
    margin: 0;
    padding: 14px;
    border-radius: 12px;
    background: rgba(2, 6, 23, 0.85);
    border: 1px solid var(--border);
    color: #cbd5e1;
    font-size: 0.78rem;
    line-height: 1.5;
    max-height: 62vh;
    overflow: auto;
    white-space: pre-wrap;
    word-break: break-word;
  }
</style>
