<script lang="ts">
  import { onMount, type Component } from 'svelte';
  import { AudioAlerts } from './lib/audio-alerts';
  import Printer from '@lucide/svelte/icons/printer';
  import ScanLine from '@lucide/svelte/icons/scan-line';
  import FolderOpen from '@lucide/svelte/icons/folder-open';
  import Layers from '@lucide/svelte/icons/layers';
  import Sidebar from './components/Sidebar.svelte';
  import Toasts from './components/Toasts.svelte';
  import PrintDialog from './components/PrintDialog.svelte';
  import Viewer from './components/Viewer.svelte';
  import FilePicker from './components/FilePicker.svelte';
  import PrinterView from './views/PrinterView.svelte';
  import FilesView from './views/FilesView.svelte';
  import ProcessView from './views/ProcessView.svelte';
  import SystemView, { type SystemTab } from './views/SystemView.svelte';
  import { connect, device, onState } from './lib/device.svelte';
  import { loadFiles } from './lib/files.svelte';
  import { loadWork } from './lib/process.svelte';
  import { ui, toast } from './lib/ui.svelte';
  import { i18n, t } from './lib/i18n.svelte';

  const ROUTES = ['printer', 'scanner', 'files', 'process', 'setup', 'network', 'wol', 'update', 'diagnostics'] as const;
  type Route = (typeof ROUTES)[number];

  function isSystemTab(r: Route): r is SystemTab {
    return r === 'setup' || r === 'network' || r === 'wol' || r === 'update' || r === 'diagnostics';
  }

  const routeTitle = (r: Route): string => {
    switch (r) {
      case 'printer':
        return t('tabPrinter');
      case 'scanner':
        return t('tabScanner');
      case 'files':
        return t('tabFiles');
      case 'process':
        return t('tabProcessTitle');
      case 'setup':
        return t('tabSetup');
      case 'network':
        return t('tabNetwork');
      case 'wol':
        return t('tabWol');
      case 'update':
        return t('tabUpdate');
      case 'diagnostics':
        return t('tabLogs');
    }
  };

  const hasScanner = $derived(Boolean(device.scan?.scanner));
  let ScannerComp = $state.raw<Component | null>(null);
  let scanSyncReady = false;

  $effect(() => {
    if (hasScanner && !scanSyncReady) {
      scanSyncReady = true;
      void import('./lib/scan.svelte').then((m) => m.initScanSync());
    }
  });

  $effect(() => {
    if (hasScanner && current === 'scanner' && !ScannerComp) {
      void import('./views/ScannerView.svelte').then((m) => {
        ScannerComp = m.default;
      });
    }
  });

  const dockItems = $derived([
    { id: 'printer' as Route, label: t('dockPrint'), icon: Printer },
    ...(hasScanner ? [{ id: 'scanner' as Route, label: t('dockScan'), icon: ScanLine }] : []),
    { id: 'files' as Route, label: t('dockFiles'), icon: FolderOpen },
    { id: 'process' as Route, label: t('dockProcess'), icon: Layers },
  ]);

  let audioEnabled = $state(false);
  let audioPending = $state(false);
  let audioReady = $state(false);
  let nextSound = 0;
  const audioSupported = typeof AudioContext !== 'undefined';
  const alerts = new AudioAlerts(
    () => localStorage,
    () => new AudioContext(),
    (state) => {
      audioEnabled = state.enabled;
      audioReady = state.ready;
      audioPending = state.pending;
      if (!state.ready) nextSound = 0;
    },
  );

  function chime(repeats: number) {
    const ctx = alerts.context;
    if (!audioEnabled || !ctx || ctx.state !== 'running') return;
    let start = Math.max(ctx.currentTime + 0.015, nextSound);
    for (let i = 0; i < repeats; i++) {
      for (const [frequency, delay] of [
        [880, 0],
        [660, 0.16],
      ]) {
        const at = start + delay;
        const note = ctx.createOscillator();
        const level = ctx.createGain();
        note.frequency.value = frequency;
        level.gain.setValueAtTime(0, at);
        level.gain.linearRampToValueAtTime(0.14, at + 0.015);
        level.gain.exponentialRampToValueAtTime(0.001, at + 0.2);
        note.connect(level).connect(ctx.destination);
        note.onended = () => {
          note.disconnect();
          level.disconnect();
        };
        note.start(at);
        note.stop(at + 0.21);
      }
      start += 0.55;
    }
    nextSound = start;
  }

  async function toggleAudio() {
    if (audioEnabled) {
      alerts.setEnabled(false);
      return;
    }
    alerts.setEnabled(true);
    if (await alerts.activate()) {
      if (device.printer?.reasons.includes('media-empty-error')) chime(3);
    } else if (audioEnabled) {
      toast(t('audioToastUnlock'), 'error');
    }
  }

  onMount(() => {
    document.documentElement.lang = i18n.lang;
    const unlock = () => {
      if (audioSupported && audioEnabled && !audioReady) void alerts.activate();
    };
    document.addEventListener('pointerdown', unlock, { capture: true, passive: true });
    document.addEventListener('keydown', unlock, true);
    return () => {
      document.removeEventListener('pointerdown', unlock, true);
      document.removeEventListener('keydown', unlock, true);
      alerts.dispose();
    };
  });

  onMount(() => {
    const unsubscribe = onState(({ printer: before }) => {
      const after = device.printer;
      if (!after) return;
      if (
        after.reasons.includes('other-error') &&
        after.message.startsWith('Máy in bị treo.') &&
        before?.message !== after.message
      )
        toast(after.message, 'error');
      if (!before) return;
      if (after.reasons.includes('media-empty-error') && !before.reasons.includes('media-empty-error')) chime(3);
      for (const job of after.jobs) {
        if (job.state === 'completed' && !before.jobs.some((old) => old.id === job.id && old.state === 'completed'))
          chime(1);
      }
    });
    return unsubscribe;
  });

  let firmware = $state('');
  onMount(() => {
    fetch('/api/setup/status', { cache: 'no-store' })
      .then((r) => (r.ok ? r.json() : null))
      .then((j) => {
        firmware = j?.firmware || '—';
      })
      .catch(() => {
        firmware = '—';
      });
  });

  let hash = $state(location.hash);
  let narrow = $state(false);

  const current = $derived.by((): Route => {
    const r = hash.replace(/^#\/?/, '').split('/')[0];
    if (!(ROUTES as readonly string[]).includes(r)) return 'printer';
    if (r === 'scanner' && !hasScanner) return 'printer';
    return r as Route;
  });

  onMount(() => {
    const mq = matchMedia('(max-width: 760px)');
    narrow = mq.matches;
    mq.addEventListener('change', (e) => (narrow = e.matches));
    const onHash = () => (hash = location.hash);
    addEventListener('hashchange', onHash);
    connect();
    loadFiles();
    loadWork();
    return () => removeEventListener('hashchange', onHash);
  });

  $effect(() => {
    void i18n.lang;
    const devName = device.printer?.name?.trim();
    const label = routeTitle(current);
    if (devName) {
      document.title = current !== 'printer' ? `${devName} · ${label}` : `${devName} · AirPrint ESP`;
    } else {
      document.title = `${label} · AirPrint ESP`;
    }
  });
</script>

<div class="app">
  <Sidebar
    {audioSupported}
    {audioEnabled}
    {audioReady}
    {audioPending}
    {toggleAudio}
    {current}
  />
  <main>
    <div class="content">
      {#if current === 'printer'}
        <PrinterView />
      {:else if current === 'scanner' && hasScanner && ScannerComp}
        <ScannerComp />
      {:else if current === 'files'}
        <FilesView />
      {:else if current === 'process'}
        <ProcessView />
      {:else if isSystemTab(current)}
        <SystemView tab={current} />
      {/if}
    </div>

    <footer class="copyright">
      <span class="credit-line">
        <b class="brand-foot">AIRPRINT ESP</b> · {t('versionLabel')}: <span class="mono">{firmware || t('readingVer')}</span> · code by:
        <a href="https://www.facebook.com/TWFyaW9uMDAx" target="_blank" rel="noopener noreferrer">Vũ Tuyển</a>
        ·
        <a class="src-link" href="https://github.com/marion001/ESP32s3_N16R8-AirPrint" target="_blank" rel="noopener noreferrer">GitHub Source</a>
      </span>
      <span class="foot-links">
        <a href="#/setup">{t('tabSetup')}</a> · <a href="#/network">{t('footerIp')}</a> · <a href="#/update">{t('footerOta')}</a> · <a href="#/diagnostics">{t('footerLogs')}</a>
      </span>
    </footer>

    {#if narrow}
      <nav class="mobile-dock" style:grid-template-columns={`repeat(${dockItems.length}, 1fr)`} aria-label={t('navQuick')}>
        {#each dockItems as d (d.id)}
          {@const Icon = d.icon}
          <a href={'#/' + d.id} class:on={current === d.id}>
            <Icon size={18} />
            <span>{d.label}</span>
          </a>
        {/each}
      </nav>
    {/if}
  </main>
</div>

{#if ui.printFile}
  <PrintDialog file={ui.printFile} onclose={() => (ui.printFile = null)} />
{/if}
{#if ui.viewFile}
  <Viewer file={ui.viewFile} onclose={() => (ui.viewFile = null)} />
{/if}
{#if ui.picker}
  <FilePicker {...ui.picker} onclose={() => (ui.picker = null)} />
{/if}
<Toasts />

<style>
  .app {
    display: flex;
    flex-direction: column;
    min-height: 100%;
  }
  main {
    min-width: 0;
    flex: 1;
    display: flex;
    flex-direction: column;
  }
  .content {
    width: 100%;
    max-width: 1120px;
    margin: 0 auto;
    padding: 20px 24px 36px;
    flex: 1;
  }
  .copyright {
    display: flex;
    flex-wrap: wrap;
    justify-content: space-between;
    align-items: center;
    gap: 10px;
    max-width: 1120px;
    width: 100%;
    margin: 0 auto;
    padding: 16px 24px 28px;
    border-top: 1px solid var(--border);
    color: var(--muted);
    font-size: 0.8rem;
  }
  .brand-foot {
    color: var(--text);
  }
  .credit-line a {
    color: var(--accent);
    text-decoration: none;
    font-weight: 600;
  }
  .credit-line .src-link {
    color: var(--accent-2);
  }
  .credit-line a:hover,
  .foot-links a:hover {
    text-decoration: underline;
    color: var(--accent);
  }
  .foot-links a {
    color: var(--muted);
    text-decoration: none;
    font-weight: 600;
  }
  .mobile-dock {
    position: sticky;
    bottom: 0;
    z-index: 20;
    display: grid;
    background: rgba(7, 11, 20, 0.92);
    backdrop-filter: blur(18px);
    -webkit-backdrop-filter: blur(18px);
    border-top: 1px solid var(--border);
    padding: 7px 10px calc(7px + env(safe-area-inset-bottom));
    gap: 6px;
  }
  .mobile-dock a {
    display: grid;
    justify-items: center;
    gap: 3px;
    padding: 7px 4px;
    border-radius: 11px;
    color: var(--muted);
    text-decoration: none;
    font-size: 0.72rem;
    font-weight: 600;
  }
  .mobile-dock a.on {
    background: var(--accent-grad);
    color: #fff;
    box-shadow: 0 4px 16px -3px rgba(6, 182, 212, 0.5);
  }
  @media (max-width: 760px) {
    .content {
      padding: 14px 12px 24px;
    }
    .copyright {
      padding: 14px 14px 18px;
    }
  }
</style>
