// Line icons, 24x24, drawn with currentColor.
const P = {
  cart: '<circle cx="9" cy="20" r="1.6"/><circle cx="18" cy="20" r="1.6"/><path d="M2 3h3l2.5 12h11l2-8H6"/>',
  chart: '<path d="M3 3v18h18"/><path d="M7 15l4-5 3 3 6-8"/>',
  spark: '<path d="M12 2l2.2 6.8L21 11l-6.8 2.2L12 20l-2.2-6.8L3 11l6.8-2.2z"/><path d="M19 17v4M17 19h4"/>',
  people: '<circle cx="9" cy="8" r="3.5"/><path d="M2.5 20c.6-4 3.2-6 6.5-6s5.9 2 6.5 6"/><path d="M16 5a3.5 3.5 0 010 6.5M17.5 14.3c2.3.6 3.7 2.5 4 5.7"/>',
  home: '<path d="M3 11l9-8 9 8"/><path d="M5 10v11h14V10"/><path d="M10 21v-6h4v6"/>',
  term: '<rect x="2" y="4" width="20" height="16" rx="3"/><path d="M6 9l3 3-3 3M12 15h6"/>',
  x: '<path d="M6 6l12 12M18 6L6 18"/>',
  bolt: '<path d="M13 2L4 14h7l-1 8 9-12h-7z"/>',
  truck: '<path d="M2 6h12v10H2zM14 10h4l4 3v3h-8"/><circle cx="6.5" cy="18" r="2"/><circle cx="17.5" cy="18" r="2"/>',
  check: '<path d="M4 12.5l5 5L20 6.5"/>',
  lock: '<rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V7a4 4 0 018 0v4"/>',
  Case: '<rect x="5" y="2" width="14" height="20" rx="2"/><circle cx="12" cy="15" r="3.5"/><path d="M9 6h6"/>',
  Motherboard: '<rect x="3" y="3" width="18" height="18" rx="2"/><rect x="7" y="7" width="6" height="6"/><path d="M17 7v6M7 17h10"/>',
  CPU: '<rect x="6" y="6" width="12" height="12" rx="2"/><rect x="10" y="10" width="4" height="4"/><path d="M9 2v4M15 2v4M9 18v4M15 18v4M2 9h4M2 15h4M18 9h4M18 15h4"/>',
  Cooler: '<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="2"/><path d="M12 10c-3-6 5-6 3-2M14 12c6-3 6 5 2 3M12 14c3 6-5 6-3 2M10 12c-6 3-6-5-2-3"/>',
  RAM: '<path d="M2 7h20v9H2zM6 16v3M10 16v3M14 16v3M18 16v3M6 10v3M10 10v3M14 10v3M18 10v3"/>',
  Storage: '<rect x="3" y="4" width="18" height="7" rx="2"/><rect x="3" y="13" width="18" height="7" rx="2"/><path d="M7 7.5h.01M7 16.5h.01"/>',
  GPU: '<path d="M2 5v15M2 7h19v10H2"/><circle cx="9" cy="12" r="3"/><circle cx="17" cy="12" r="2"/>',
  Cooling: '<circle cx="12" cy="12" r="2"/><path d="M12 10C10 4 16 2 16 6c0 2-2 3-4 4M14 12c6-2 8 4 4 4-2 0-3-2-4-4M12 14c2 6-4 8-4 4 0-2 2-3 4-4M10 12C4 14 2 8 6 8c2 0 3 2 4 4"/>',
  Sell: '<path d="M20 13l-7 7-9-9V4h7zM8 8h.01"/>',
  Cable: '<path d="M7 3v4M11 3v4M5 7h8v3a4 4 0 0 1-8 0V7zM9 14v3a4 4 0 0 0 8 0V8a3 3 0 0 1 3-3"/>',
  Rack: '<rect x="5" y="2" width="14" height="20" rx="1.5"/><path d="M8 6h8M8 10h8M8 14h8M8 18h8"/>',
  Prebuilt: '<path d="M3 7l9-4 9 4v10l-9 4-9-4z"/><path d="M3 7l9 4 9-4M12 11v10"/>',
  PSU: '<rect x="3" y="5" width="18" height="14" rx="2"/><path d="M13 8l-3 5h4l-3 4"/>',
  wifi: '<path d="M3 9a14 14 0 0118 0M6.5 13a9 9 0 0111 0M10 17a3.5 3.5 0 014 0"/>',
  power: '<path d="M12 2v9"/><path d="M6.3 6a8.5 8.5 0 1011.4 0"/>',
  undo: '<path d="M9 7L4 12l5 5"/><path d="M4 12h10a6 6 0 010 12"/>',
  box: '<path d="M3 7l9-4 9 4v10l-9 4-9-4zM3 7l9 4 9-4M12 11v10"/>',
  server: '<rect x="3" y="3" width="18" height="18" rx="2"/><path d="M3 9h18M3 15h18M7 6h.01M7 12h.01M7 18h.01"/>'
};
function icon(n, size) {
  return '<svg class="ic" width="' + (size || 24) + '" height="' + (size || 24) + '" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round">' + (P[n] || '') + '</svg>';
}
