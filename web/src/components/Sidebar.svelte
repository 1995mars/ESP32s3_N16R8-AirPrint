<script lang="ts">
  import Printer from '@lucide/svelte/icons/printer';
  import ScanLine from '@lucide/svelte/icons/scan-line';
  import FolderOpen from '@lucide/svelte/icons/folder-open';
  import Layers from '@lucide/svelte/icons/layers';
  import Volume2 from '@lucide/svelte/icons/volume-2';
  import VolumeX from '@lucide/svelte/icons/volume-x';
  import Languages from '@lucide/svelte/icons/languages';
  import { device } from '../lib/device.svelte';
  import { files } from '../lib/files.svelte';
  import { work } from '../lib/process.svelte';
  import { i18n, t, toggleLang } from '../lib/i18n.svelte';

  let {
    current,
    audioSupported,
    audioEnabled,
    audioReady,
    audioPending,
    toggleAudio,
  }: {
    current: string;
    audioSupported: boolean;
    audioEnabled: boolean;
    audioReady: boolean;
    audioPending: boolean;
    toggleAudio: () => void;
  } = $props();

  const hasScanner = $derived(Boolean(device.scan?.scanner));

  const items = $derived([
    { id: 'printer', label: t('tabPrinter'), icon: Printer },
    ...(hasScanner ? [{ id: 'scanner', label: t('tabScanner'), icon: ScanLine }] : []),
    {
      id: 'files',
      label: t('tabFiles'),
      icon: FolderOpen,
      badge: files.loaded && files.list.length ? String(files.list.length) : '',
    },
    {
      id: 'process',
      label: t('tabProcess'),
      icon: Layers,
      badge: work.items.length ? String(work.items.length) : '',
    },
  ]);

  const utilTabs = $derived([
    { id: 'setup', label: t('tabSetup') },
    { id: 'network', label: t('tabNetwork') },
    { id: 'wol', label: t('tabWol') },
    { id: 'update', label: t('tabUpdate') },
    { id: 'diagnostics', label: t('tabLogs') },
  ]);

  function reloadPage(e: MouseEvent) {
    e.preventDefault();
    if (location.pathname !== '/' || location.hash) {
      history.replaceState(null, '', '/');
    }
    location.reload();
  }
</script>

<header class="sidebar" aria-label={t('navMain')}>
  <div class="nav-wrap">
    <div class="nav-glass">
      <a class="brand" href="/" onclick={reloadPage} title={t('reloadTitle')}>
        <div class="mark" aria-hidden="true">
          <Printer size={18} strokeWidth={2.2} />
        </div>
        <div class="grow">
          <div class="brand-name">AirPrint ESP</div>
          <div class="brand-sub ellipsis">{device.printer?.name || 'AirPrint ESP'}</div>
        </div>
      </a>

      <nav class="tabs" aria-label={t('navFuncs')}>
        {#each items as it (it.id)}
          {@const Icon = it.icon}
          <a href={'#/' + it.id} class:on={current === it.id} aria-current={current === it.id ? 'page' : undefined}>
            <span class="ic"><Icon size={16} /></span>
            <span class="txt">
              <span class="label">
                {it.label}
                {#if it.badge}<span class="cnt">{it.badge}</span>{/if}
              </span>
            </span>
          </a>
        {/each}
      </nav>

      <div class="utils">
        {#each utilTabs as u (u.id)}
          <a
            class="util"
            class:on={current === u.id}
            href={'#/' + u.id}
            aria-current={current === u.id ? 'page' : undefined}
          >
            {u.label}
          </a>
        {/each}
        {#if audioSupported}
          <button
            class="util audio-btn"
            class:active={audioEnabled}
            type="button"
            onclick={toggleAudio}
            disabled={audioPending && !audioEnabled}
            title={audioEnabled ? t('audioTipOn') : t('audioTipOff')}
          >
            {#if audioEnabled}<Volume2 size={14} />{:else}<VolumeX size={14} />{/if}
            <span>{audioEnabled ? t('audioOn') : t('audioOff')}</span>
          </button>
        {/if}
        <button
          class="util lang-btn"
          type="button"
          onclick={toggleLang}
          title={i18n.lang === 'vi' ? 'Switch to English' : 'Chuyển sang Tiếng Việt'}
        >
          <Languages size={14} />
          <span class="mono">{i18n.lang === 'vi' ? 'VI | EN' : 'EN | VI'}</span>
        </button>
      </div>
    </div>

    {#if audioSupported && audioEnabled && !audioReady}
      <p class="audio-note small">{t('audioNote')}</p>
    {/if}
  </div>
</header>

<style>
  .sidebar {
    position: sticky;
    top: 0;
    z-index: 30;
    padding: 12px 24px 6px;
  }
  .nav-wrap {
    max-width: 1120px;
    margin: 0 auto;
  }
  .nav-glass {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
    flex-wrap: wrap;
    padding: 9px 14px;
    border-radius: 18px;
    background: rgba(15, 23, 42, 0.84);
    border: 1px solid rgba(148, 163, 184, 0.18);
    backdrop-filter: blur(20px);
    -webkit-backdrop-filter: blur(20px);
    box-shadow: 0 12px 32px -8px rgba(0, 0, 0, 0.55);
  }
  .brand {
    display: flex;
    align-items: center;
    gap: 10px;
    min-width: 0;
    text-decoration: none;
    color: inherit;
  }
  .mark {
    display: grid;
    place-items: center;
    width: 36px;
    height: 36px;
    border-radius: 11px;
    background: var(--accent-grad);
    color: #fff;
    flex: none;
    box-shadow: 0 0 22px -2px rgba(56, 189, 248, 0.55);
  }
  .brand-name {
    font-weight: 800;
    font-size: 0.94rem;
    letter-spacing: -0.02em;
    color: #fff;
    line-height: 1.15;
  }
  .brand-sub {
    font-size: 0.74rem;
    color: var(--muted);
    max-width: 170px;
  }
  .tabs {
    display: inline-flex;
    align-items: center;
    gap: 4px;
    padding: 4px;
    border-radius: 13px;
    background: rgba(2, 6, 23, 0.6);
    border: 1px solid rgba(148, 163, 184, 0.13);
  }
  .tabs a {
    display: inline-flex;
    align-items: center;
    gap: 7px;
    padding: 7px 13px;
    border-radius: 9px;
    color: var(--muted);
    text-decoration: none;
    font-weight: 600;
    font-size: 0.85rem;
    transition: background 0.14s, color 0.14s, box-shadow 0.14s;
  }
  .tabs a:hover {
    color: #fff;
    background: rgba(30, 41, 59, 0.6);
  }
  .tabs a.on {
    background: var(--accent-grad);
    color: #fff;
    box-shadow: 0 4px 16px -3px rgba(6, 182, 212, 0.55);
  }
  .ic {
    display: grid;
    place-items: center;
    flex: none;
  }
  .cnt {
    font-size: 0.72rem;
    padding: 1px 6px;
    border-radius: 999px;
    background: rgba(255, 255, 255, 0.14);
    margin-left: 4px;
  }
  .utils {
    display: flex;
    align-items: center;
    gap: 6px;
    flex-wrap: wrap;
  }
  .util {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    padding: 6px 10px;
    border-radius: 9px;
    border: 1px solid rgba(148, 163, 184, 0.16);
    background: rgba(30, 41, 59, 0.68);
    color: #cbd5e1;
    text-decoration: none;
    font-size: 0.79rem;
    font-weight: 600;
    cursor: pointer;
    transition: border-color 0.14s, color 0.14s, background 0.14s;
  }
  .util:hover {
    border-color: rgba(56, 189, 248, 0.45);
    color: #fff;
    background: rgba(51, 65, 85, 0.78);
  }
  .util.on {
    background: var(--accent-grad);
    border-color: transparent;
    color: #fff;
    box-shadow: 0 4px 14px -3px rgba(6, 182, 212, 0.5);
  }
  .audio-btn.active,
  .lang-btn:hover {
    border-color: rgba(56, 189, 248, 0.48);
    background: var(--accent-soft);
    color: var(--accent);
  }
  .lang-btn {
    border-color: rgba(56, 189, 248, 0.3);
    color: #bae6fd;
  }
  .audio-note {
    color: var(--warn);
    margin-top: 8px;
    text-align: right;
  }
  @media (max-width: 760px) {
    .sidebar {
      padding: 8px 10px 4px;
    }
    .nav-glass {
      padding: 8px 10px;
      gap: 8px;
      border-radius: 14px;
    }
    .tabs {
      width: 100%;
      overflow-x: auto;
      justify-content: space-between;
    }
    .tabs a {
      flex: 1;
      justify-content: center;
      padding: 7px 8px;
      font-size: 0.8rem;
      white-space: nowrap;
    }
    .utils {
      width: 100%;
      justify-content: space-between;
      gap: 5px;
    }
    .util {
      padding: 5px 8px;
      font-size: 0.74rem;
    }
  }
</style>
