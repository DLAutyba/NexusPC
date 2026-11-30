(() => {
  'use strict';
  const data = window.NEXUSPC_DATA || {};
  const $ = (s, root = document) => root.querySelector(s);
  const $$ = (s, root = document) => [...root.querySelectorAll(s)];
  const state = { tab: 'docs', filter: 'all', search: '', guide: 'windows' };
  const toastNode = $('#toast');
  let toastTimer;

  function toast(message) {
    if (!toastNode) return;
    toastNode.textContent = message;
    toastNode.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toastNode.classList.remove('show'), 2200);
  }
  function escapeHtml(value) {
    return String(value ?? '').replace(/[&<>"']/g, char => ({
      '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
    })[char]);
  }
  async function copyText(value) {
    try {
      await navigator.clipboard.writeText(value);
    } catch {
      const area = document.createElement('textarea');
      area.value = value;
      area.style.position = 'fixed';
      area.style.opacity = '0';
      document.body.append(area);
      area.select();
      document.execCommand('copy');
      area.remove();
    }
    toast('Скопировано в буфер обмена');
  }
  const repoRoot = String(data.github?.repoRoot || 'https://github.com/DLAutyba/NexusPC').replace(/\/+$/, '');
  const branch = String(data.github?.branch || 'main');
  function githubBlob(path) {
    if (!path) return repoRoot;
    const safePath = path.split('/').map(encodeURIComponent).join('/');
    return `${repoRoot}/blob/${encodeURIComponent(branch)}/${safePath}`;
  }
  function setTab(name) {
    if (!['docs', 'roadmap', 'archive'].includes(name)) name = 'docs';
    state.tab = name;
    $$('.tab').forEach(section => section.classList.toggle('active', section.id === `tab-${name}`));
    $$('.nav-item[data-tab]').forEach(button => button.classList.toggle('active', button.dataset.tab === name));
    const heading = $(`#tab-${name}`);
    if (heading && $('#top-title')) $('#top-title').textContent = heading.dataset.title;
    history.replaceState(null, '', `#${name}`);
    if (name === 'archive') renderArchive();
    window.scrollTo({ top: 0, behavior: 'smooth' });
    $('#sidebar')?.classList.remove('mobile-open');
  }
  $$('[data-tab]').forEach(button => button.addEventListener('click', () => {
    setTab(button.dataset.tab);
    if (button.dataset.filter) setFilter(button.dataset.filter);
  }));
  window.addEventListener('hashchange', () => setTab(location.hash.slice(1)));
  if (location.hash) setTab(location.hash.slice(1));

  // Platform-specific quick-start switch.
  $$('[data-guide]').forEach(button => button.addEventListener('click', () => {
    state.guide = button.dataset.guide;
    $$('[data-guide]').forEach(item => item.classList.toggle('active', item === button));
    $('#guide-windows')?.classList.toggle('hidden', state.guide !== 'windows');
    $('#guide-linux')?.classList.toggle('hidden', state.guide !== 'linux');
  }));
  $$('[data-copy]').forEach(button => button.addEventListener('click', () => copyText(button.dataset.copy)));

  // Public archive: search, filters, direct downloads and read-only GitHub source links.
  const records = (data.archive || []).filter(record => record.included === true);
  if ($('#stat-unique')) $('#stat-unique').textContent = String(records.length);
  if ($('#archive-total')) $('#archive-total').textContent = String(records.length);
  if ($('#count-all')) $('#count-all').textContent = String(records.length);
  $('#archive-search')?.addEventListener('input', event => {
    state.search = event.target.value.toLowerCase().trim();
    renderArchive();
  });
  $$('#archive-filters [data-filter]').forEach(button => button.addEventListener('click', () => setFilter(button.dataset.filter)));
  function setFilter(value) {
    state.filter = value;
    $$('#archive-filters [data-filter]').forEach(button => button.classList.toggle('active', button.dataset.filter === value));
    renderArchive();
  }
  function formatBytes(bytes) {
    return bytes >= 1024 * 1024 ? `${(bytes / 1024 / 1024).toFixed(2)} MB` : `${Math.round(bytes / 1024)} KB`;
  }
  function formatDate(value) {
    if (!value) return 'DATE NOT RECORDED';
    const date = new Date(value);
    if (Number.isNaN(date.getTime())) return 'DATE NOT RECORDED';
    return date.toLocaleString('ru-RU', { day: '2-digit', month: 'short', hour: '2-digit', minute: '2-digit', timeZone: 'Europe/Berlin' });
  }
  function renderArchive() {
    const container = $('#archive-list');
    if (!container) return;
    const visible = records.filter(record => {
      const familyMatch = state.filter === 'all' || record.family === state.filter;
      const haystack = [record.name, record.platform, record.sha256].join(' ').toLowerCase();
      return familyMatch && (!state.search || haystack.includes(state.search));
    });
    if ($('#archive-shown')) $('#archive-shown').textContent = `${visible.length} ITEMS SHOWN`;
    $('#archive-empty')?.classList.toggle('hidden', visible.length !== 0);
    container.innerHTML = visible.map(record => {
      const fileLink = record.localPath ? encodeURI(record.localPath) : '';
      const sourceLink = githubBlob(record.repoPath);
      const category = record.family === 'linux' ? 'LINUX SOURCE' :
        record.family === 'claude' ? 'CLAUDE EXPERIMENT' :
        record.family === 'original' ? 'ORIGINAL SNAPSHOT' : 'ZCODE SOURCE';
      const copies = record.copies > 1 ? ` · ${record.copies} identical uploads` : '';
      return `<article class="archive-item">
        <div class="archive-file"><div class="file-type">ZIP</div><div class="file-name-wrap">
          <span class="file-name" title="${escapeHtml(record.name)}">${escapeHtml(record.name)}</span>
          <div class="file-meta">${formatDate(record.createdAt)} · ${formatBytes(record.bytes)} · ${record.entries} files · ${escapeHtml(category)}${copies}</div>
        </div></div>
        <div class="archive-platform">${escapeHtml(record.platform)}<small>${escapeHtml(record.repoPath)}</small></div>
        <div class="archive-hash" title="${escapeHtml(record.sha256)}">SHA ${escapeHtml(record.sha256.slice(0, 16))}…</div>
        <div class="archive-actions">
          ${fileLink ? `<a class="mini-action" href="${fileLink}" download>DOWNLOAD ↓</a>` : ''}
          <a class="mini-action" href="${sourceLink}" target="_blank" rel="noopener noreferrer">SOURCE ↗</a>
        </div>
      </article>`;
    }).join('');
  }
  renderArchive();
})();
