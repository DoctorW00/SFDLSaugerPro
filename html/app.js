const { createApp } = Vue;

const { ref, computed, watch, nextTick, onMounted } = Vue;

async function getJSON(url) {
  const r = await fetch(url);
  return r.json();
}

async function postJSON(url, body) {
  const r = await fetch(url, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: body !== undefined ? JSON.stringify(body) : undefined,
  });
  return r.json();
}

// Kategorien + Labels aus settings.ui (Desktop-GUI). API-Keys bleiben unverändert.
const SETTINGS_SCHEMA = [
  { name: 'Allgemein', fields: [
    { key: 'sizeUnitsDecimal', label: 'Größenangaben: dezimal (KB/MB) statt binär (KiB/MiB)' },
    { key: 'downloadUseChunks', label: 'Chunks: parallele Teile pro Download' },
    { key: 'downloadPath', label: 'Downloadpfad:' },
    { key: 'flatDownloads', label: 'Keine Unterordner erstellen' },
    { key: 'speedLimitKB', label: 'Bandbreite (KB/s)' },
    { key: 'ftpTimeout', label: 'FTP-Timeout:' },
    { key: 'ftpTimeoutTransfer', label: 'FTP-Transfer-Timeout:' },
    { key: 'ftpDebug', label: 'FTP Debug im Log anzeigen' },
    { key: 'ftpRetry', label: 'Automatisch neuen Download-Versuch starten' },
    { key: 'crc32Check', label: 'CRC32 prüfen' },
    { key: 'sfvCheck', label: 'SFV prüfen' },
    { key: 'unrarUseInternal', label: 'UnRAR: interne Entpackung verwenden' },
    { key: 'unrarPath', label: 'UnRAR: Pfad zur unrar.exe' },
    { key: 'unrarAutoExtract', label: 'RAR Dateien automatisch auspacken' },
    { key: 'unrarAutoDelete', label: 'RAR nach dem erfolgreichen Auspacken löschen' },
    { key: 'playSoundFinish', label: 'Sound beim Abschluss abspielen' },
    { key: 'speedreportCreate', label: 'Speedreport: erstellen' },
    { key: 'speedreportListFiles', label: 'Speedreport: Dateiliste' },
    { key: 'speedreportAutoOpen', label: 'Speedreport: automatisch öffnen' },
    { key: 'filewatcher', label: 'Überwachung: aktiv' },
    { key: 'filewatcherPath', label: 'Überwachung: Pfad' },
    { key: 'filewatcherInterval', label: 'Überwachung: Intervall (s)' },
    { key: 'autoDownloads', label: 'Auto Download' },
    { key: 'sfdlMoveFileToDownload', label: 'Verschiebe die SFDL Datei automatisch' },
    { key: 'shutdownPc', label: 'System nach letztem Download herunterfahren' },
    { key: 'customCommands', label: 'Befehle (JSON)' },
    { key: 'devMode', label: 'Dev-Modus' },
    { key: 'maxDownloads', label: 'Max. parallele Downloads' },
    { key: 'lastSFDLpath', label: 'Letzter SFDL-Pfad' },
    { key: 'sfdlSourcePath', label: 'SFDL-Quellpfad' },
    { key: 'exPathFilezilla', label: 'FTP: Filezilla-Pfad' },
    { key: 'exPathFtpRushV2', label: 'FTP: FTP Rush V2-Pfad' },
    { key: 'exPathWinSCP', label: 'FTP: WinSCP-Pfad' },
    { key: 'exPathFlashFXP', label: 'FTP: FlashFXP-Pfad' },
  ]},
  { name: 'SFDL', fields: [
    { key: 'sfdlPasswords', label: 'Passwörter' },
  ]},
  { name: 'Proxy', fields: [
    { key: 'ftpProxyHost', label: 'FTP Proxy: Host' },
    { key: 'ftpProxyPort', label: 'FTP Proxy: Port' },
    { key: 'ftpProxyUser', label: 'FTP Proxy: Benutzer' },
    { key: 'ftpProxyPass', label: 'FTP Proxy: Passwort' },
  ]},
  { name: 'Ausnahmen', fields: [
    { key: 'excludeFilesFromDownload', label: 'Ausnahmen (Regex, eine pro Zeile)' },
  ]},
  { name: 'Benachrichtigung', fields: [
    { key: 'sendNotifications', label: 'Nachricht bei fertigem Download senden' },
    { key: 'sendEmail', label: 'E-Mail: aktiv' },
    { key: 'emailSenderName', label: 'E-Mail: Absender-Name' },
    { key: 'emailSenderMailadress', label: 'E-Mail: Absender-Adresse' },
    { key: 'emailRcvName', label: 'E-Mail: Empfänger-Name' },
    { key: 'emailRcvMailadress', label: 'E-Mail: Empfänger-Adresse' },
    { key: 'emailHost', label: 'E-Mail: SMTP Host' },
    { key: 'emailPort', label: 'E-Mail: SMTP Port' },
    { key: 'emailUsername', label: 'E-Mail: SMTP Benutzer' },
    { key: 'emailPassword', label: 'E-Mail: SMTP Passwort' },
    { key: 'sendPushover', label: 'Pushover: aktiv' },
    { key: 'pushoverToken', label: 'Pushover: Token' },
    { key: 'pushoverUser', label: 'Pushover: User' },
    { key: 'sendPushsafer', label: 'Pushsafer: aktiv' },
    { key: 'pushsaferToken', label: 'Pushsafer: Token' },
  ]},
  { name: 'Webserver', fields: [
    { key: 'webserverAutostart', label: 'Webserver automatisch beim Start starten' },
    { key: 'webserverHost', label: 'IP Adresse (0.0.0.0 = alle IPs)' },
    { key: 'webserverPort', label: 'Port' },
    { key: 'webserverUploadPath', label: 'Zielpfad für SFDL Uploads' },
    { key: 'webserverPassword', label: 'Passwort' },
  ]},
];

const App = {
  setup() {
    const page = ref('downloads');
    const sessions = ref([]);
    const activeId = ref(null);
    const activeFiles = ref([]);
    const activeStatus = ref({});
    const activeData = ref([]);
    const logs = ref([]);
    const logsText = computed(() => logs.value.join('\n'));
    const serverUp = ref(true);
    const proMode = ref(false);
    const uploading = ref(false);
    const selectedFile = ref(null);
    const checkboxesEditable = ref(true);
    const fileInput = ref(null);
    const logBox = ref(null);

    function go(p) { page.value = p; }

    // --- Einstellungen ---
    const settings = ref({});
    const settingsSaving = ref(false);
    const settingsMsg = ref('');
    const settingsErr = ref(false);

    const settingsGroups = computed(() => {
      const known = new Set();
      SETTINGS_SCHEMA.forEach(g => g.fields.forEach(f => known.add(f.key)));
      const groups = SETTINGS_SCHEMA
        .map(g => ({ name: g.name, fields: g.fields.filter(f => settings.value[f.key] !== undefined) }))
        .filter(g => g.fields.length);
      const extra = Object.keys(settings.value).filter(k => !known.has(k)).map(k => ({ key: k, label: k }));
      if (extra.length) groups.push({ name: 'Weitere', fields: extra });
      return groups;
    });

    async function loadSettings() {
      try {
        settings.value = await getJSON('/api/settings');
        settingsMsg.value = ''; settingsErr.value = false;
      } catch (e) { settingsMsg.value = 'Fehler beim Laden'; settingsErr.value = true; }
    }

    async function saveSettings() {
      settingsSaving.value = true; settingsMsg.value = ''; settingsErr.value = false;
      try {
        const r = await postJSON('/api/settings', settings.value);
        if (r && r.ok) { settingsMsg.value = 'Gespeichert.'; }
        else { settingsMsg.value = 'Fehler beim Speichern'; settingsErr.value = true; }
      } catch (e) { settingsMsg.value = 'Fehler beim Speichern'; settingsErr.value = true; }
      settingsSaving.value = false;
    }

    // --- Datei-Browser ---
    const fbDir = ref('');
    const fbEntries = ref([]);
    const fbMsg = ref('');
    const fbErr = ref(false);
    const fbNewDir = ref('');

    function fbSize(n) {
      if (n < 1024) return n + ' B';
      if (n < 1024 * 1024) return (n / 1024).toFixed(1) + ' KB';
      return (n / 1024 / 1024).toFixed(1) + ' MB';
    }

    async function fbLoad() {
      try {
        const arr = await getJSON('/api/files/list?path=' + encodeURIComponent(fbDir.value));
        fbEntries.value = Array.isArray(arr) ? arr : [];
        fbMsg.value = ''; fbErr.value = false;
      } catch (e) { fbMsg.value = 'Fehler beim Laden'; fbErr.value = true; fbEntries.value = []; }
    }

    function fbUp() {
      const parts = fbDir.value.split('/').filter(Boolean);
      parts.pop();
      fbDir.value = parts.join('/');
      fbLoad();
    }

    function fbOpen(e) {
      fbDir.value = fbDir.value ? fbDir.value + '/' + e.name : e.name;
      fbLoad();
    }

    async function fbInfo(e) {
      const p = fbDir.value ? fbDir.value + '/' + e.name : e.name;
      const o = await getJSON('/api/files/info?path=' + encodeURIComponent(p));
      fbMsg.value = JSON.stringify(o); fbErr.value = !!(o && o.error);
    }

    async function fbRename(e) {
      const from = fbDir.value ? fbDir.value + '/' + e.name : e.name;
      const to = prompt('Neuer Name:', e.name);
      if (!to) return;
      const r = await postJSON('/api/files/rename', { from, to });
      fbMsg.value = r && r.error ? r.error : 'Umbenannt.'; fbErr.value = !!(r && r.error);
      await fbLoad();
    }

    async function fbDelete(e) {
      if (!confirm('Löschen: ' + e.name + ' (Ordner rekursiv?)')) return;
      const recursive = e.isDir && confirm('Ordner rekursiv löschen?');
      const p = fbDir.value ? fbDir.value + '/' + e.name : e.name;
      const r = await postJSON('/api/files/delete', { path: p, recursive: !!recursive });
      fbMsg.value = r && r.error ? r.error : 'Gelöscht.'; fbErr.value = !!(r && r.error);
      await fbLoad();
    }

    async function fbMove(e) {
      const from = fbDir.value ? fbDir.value + '/' + e.name : e.name;
      const to = prompt('Ziel-Pfad (relativ zum Download-Verzeichnis):', '');
      if (!to) return;
      const r = await postJSON('/api/files/move', { from, to });
      fbMsg.value = r && r.error ? r.error : 'Verschoben.'; fbErr.value = !!(r && r.error);
      await fbLoad();
    }

    async function fbMkdir() {
      if (!fbNewDir.value) return;
      const p = fbDir.value ? fbDir.value + '/' + fbNewDir.value : fbNewDir.value;
      const r = await postJSON('/api/files/mkdir', { path: p });
      fbMsg.value = r && r.error ? r.error : 'Ordner angelegt.'; fbErr.value = !!(r && r.error);
      fbNewDir.value = '';
      await fbLoad();
    }

    const activeSession = computed(() => sessions.value.find(s => s.id === activeId.value) || {});
    const allChecked = computed(() => activeFiles.value.length > 0 && activeFiles.value.every(f => f.checked));

    watch(logsText, async () => {
      await nextTick();
      if (logBox.value) logBox.value.scrollTop = logBox.value.scrollHeight;
    });

    async function refresh() {
      try {
        const list = await getJSON('/api/sessions');
        sessions.value = Array.isArray(list) ? list : [];
        if (!sessions.value.length) activeId.value = null;
        else if (!sessions.value.some(s => s.id === activeId.value)) activeId.value = sessions.value[0].id;
      } catch (e) { serverUp.value = false; }
    }

    async function refreshActive() {
      if (!activeId.value) { activeFiles.value = []; activeStatus.value = {}; activeData.value = []; return; }
      const id = activeId.value;
      const [files, status, data] = await Promise.all([
        getJSON(`/api/sessions/${encodeURIComponent(id)}/files`),
        getJSON(`/api/sessions/${encodeURIComponent(id)}/status`),
        getJSON(`/api/sessions/${encodeURIComponent(id)}/data`),
      ]);
      if (activeId.value !== id) return;
      activeFiles.value = Array.isArray(files) ? files : [];
      activeStatus.value = (status && !status.error) ? status : {};
      activeData.value = Array.isArray(data) ? data : [];
    }

    async function act(action, id) {
      const target = id || activeId.value;
      if (!target) return;
      await postJSON(`/api/sessions/${encodeURIComponent(target)}/${action}`);
      await refresh();
      await refreshActive();
    }

    async function onRowCheck(f) {
      if (!activeId.value) return;
      await postJSON(`/api/sessions/${encodeURIComponent(activeId.value)}/checkboxes`, { rows: { [f.index]: f.checked } });
    }

    async function toggleAll(ev) {
      if (!activeId.value) return;
      await postJSON(`/api/sessions/${encodeURIComponent(activeId.value)}/checkboxes`, { all: ev.target.checked });
      await refreshActive();
    }

    function onFileChosen(ev) { selectedFile.value = ev.target.files[0] || null; }

    async function uploadSfdl() {
      if (!selectedFile.value) return;
      uploading.value = true;
      try {
        const text = await selectedFile.value.text();
        const r = await fetch('/xml-api', {
          method: 'POST',
          headers: { 'X-File-Name': encodeURIComponent(selectedFile.value.name) },
          body: text,
        });
        if (r.ok) { await refresh(); await refreshActive(); }
      } finally {
        uploading.value = false;
        selectedFile.value = null;
        if (fileInput.value) fileInput.value.value = '';
      }
    }

    async function refreshConfig() {
      try {
        const c = await getJSON('/api/config');
        proMode.value = !!(c && c.devMode);
      } catch (e) {}
    }

    async function pollLogs() {
      try {
        const arr = await getJSON('/api/logs');
        logs.value = (Array.isArray(arr) ? arr : []).slice(-200).map(s => s.replace(/<br\s*\/?>/g, ''));
      } catch (e) {}
    }

    onMounted(async () => {
      await refreshConfig();
      await refresh();
      await refreshActive();
      await pollLogs();
      await loadSettings();
      await fbLoad();
      setInterval(async () => { await refresh(); await refreshActive(); }, 1500);
      setInterval(pollLogs, 3000);
    });

    return {
      page, go,
      sessions, activeId, activeFiles, activeStatus, activeData, activeSession, allChecked,
      logsText, serverUp, proMode, uploading, selectedFile, checkboxesEditable, fileInput, logBox,
      refresh, refreshActive, act, onRowCheck, toggleAll, onFileChosen, uploadSfdl, refreshConfig,
      settings, settingsGroups, settingsSaving, settingsMsg, settingsErr, loadSettings, saveSettings,
      fbDir, fbEntries, fbMsg, fbErr, fbNewDir, fbSize, fbLoad, fbUp, fbOpen, fbInfo, fbRename, fbDelete, fbMove, fbMkdir,
    };
  },
};

createApp(App).mount('#app');
