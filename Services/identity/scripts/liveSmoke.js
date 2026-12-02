'use strict';

/**
 * scripts/liveSmoke.js — production smoke test against a live ODYSSEY identity service.
 *
 *   node scripts/liveSmoke.js https://odyssey-identity.onrender.com
 *
 * Uses throwaway accounts (@example.com, random) and deletes every account it creates
 * through the real deletion endpoints (in-app and public web flow). Prints only check
 * names and HTTP status codes: never passwords, access tokens or refresh tokens.
 * Exit code 0 = all checks passed.
 */

const crypto = require('crypto');

const BASE = (process.argv[2] || process.env.ODYSSEY_IDENTITY_URL || '').replace(/\/$/, '');
if (!/^https:\/\//.test(BASE)) {
  console.error('usage: node scripts/liveSmoke.js https://<identity-host>');
  process.exit(2);
}

const results = [];
function check(name, ok, detail = '') {
  results.push({ name, ok });
  console.log(`${ok ? 'PASS' : 'FAIL'}  ${name}${detail ? `  (${detail})` : ''}`);
}

async function call(method, path, { body, token, timeoutMs = 90000 } = {}) {
  const headers = { Accept: 'application/json' };
  if (body !== undefined) headers['Content-Type'] = 'application/json';
  if (token) headers.Authorization = `Bearer ${token}`;
  const res = await fetch(BASE + path, {
    method,
    headers,
    body: body === undefined ? undefined : JSON.stringify(body),
    signal: AbortSignal.timeout(timeoutMs),
  });
  let json = null;
  try { json = await res.json(); } catch { /* html or empty */ }
  return { status: res.status, json, headers: res.headers };
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const rand = () => crypto.randomBytes(6).toString('hex');
const password = () => `Smoke-${crypto.randomBytes(12).toString('base64url')}`; // kept in memory only

async function main() {
  // ---- liveness / readiness (tolerate a cold start)
  let live;
  for (let i = 0; i < 6; i += 1) {
    try { live = await call('GET', '/health/live'); if (live.status === 200) break; } catch { /* waking */ }
    await sleep(5000);
  }
  check('root/liveness', live && live.status === 200, `HTTP ${live && live.status}`);
  const root = await call('GET', '/');
  check('root endpoint', root.status === 200 && root.json && root.json.service === 'odyssey-identity', `HTTP ${root.status}`);
  const ready = await call('GET', '/health/ready');
  check('readiness/database', ready.status === 200 && ready.json.db === 'connected', `db=${ready.json && ready.json.db}`);

  // ---- registration / login
  const A = { email: `smoke-a-${rand()}@example.com`, password: password() };
  const reg = await call('POST', '/api/v1/auth/register', { body: { email: A.email, password: A.password, displayName: 'Smoke A' } });
  check('registration', reg.status === 201 && reg.json.data.user.role === 'player', `HTTP ${reg.status}`);
  const dup = await call('POST', '/api/v1/auth/register', { body: { email: A.email, password: A.password, displayName: 'Dup' } });
  check('duplicate registration rejected', dup.status === 409, `HTTP ${dup.status}`);

  const login = await call('POST', '/api/v1/auth/login', { body: { email: A.email, password: A.password } });
  check('login', login.status === 200 && Boolean(login.json.data.accessToken), `HTTP ${login.status}`);
  let access = login.json.data.accessToken;
  let refresh = login.json.data.refreshToken;

  const bad = await call('POST', '/api/v1/auth/login', { body: { email: A.email, password: 'wrong-password-123' } });
  const unknown = await call('POST', '/api/v1/auth/login', { body: { email: `nobody-${rand()}@example.com`, password: 'wrong-password-123' } });
  check('invalid login rejected (no enumeration)', bad.status === 401 && unknown.status === 401
    && bad.json.error.message === unknown.json.error.message, `HTTP ${bad.status}/${unknown.status}`);

  // ---- access token validation
  const me = await call('GET', '/api/v1/users/me', { token: access });
  check('access token accepted', me.status === 200 && me.json.data.email === A.email.toLowerCase(), `HTTP ${me.status}`);
  const garbage = await call('GET', '/api/v1/users/me', { token: 'not.a.token' });
  check('invalid access token rejected', garbage.status === 401, `HTTP ${garbage.status}`);
  const none = await call('GET', '/api/v1/users/me');
  check('missing token rejected', none.status === 401, `HTTP ${none.status}`);

  // ---- refresh rotation + reuse detection
  const r1 = await call('POST', '/api/v1/auth/refresh', { body: { refreshToken: refresh } });
  check('refresh rotation', r1.status === 200 && r1.json.data.refreshToken !== refresh, `HTTP ${r1.status}`);
  const reuse = await call('POST', '/api/v1/auth/refresh', { body: { refreshToken: refresh } });
  check('old refresh token reuse detected', reuse.status === 401 && reuse.json.error.code === 'AUTH_REFRESH_REUSE_DETECTED',
    `HTTP ${reuse.status} ${reuse.json && reuse.json.error && reuse.json.error.code}`);
  const afterReuse = await call('POST', '/api/v1/auth/refresh', { body: { refreshToken: r1.json.data.refreshToken } });
  check('whole token family revoked after reuse', afterReuse.status === 401, `HTTP ${afterReuse.status}`);

  // ---- logout
  const l2 = await call('POST', '/api/v1/auth/login', { body: { email: A.email, password: A.password } });
  const out = await call('POST', '/api/v1/auth/logout', { body: { refreshToken: l2.json.data.refreshToken } });
  const afterOut = await call('POST', '/api/v1/auth/refresh', { body: { refreshToken: l2.json.data.refreshToken } });
  check('logout revokes refresh token', out.status === 204 && afterOut.status === 401, `HTTP ${out.status}/${afterOut.status}`);

  // ---- logout all devices
  const dev1 = await call('POST', '/api/v1/auth/login', { body: { email: A.email, password: A.password } });
  const dev2 = await call('POST', '/api/v1/auth/login', { body: { email: A.email, password: A.password } });
  await sleep(1500); // iat has 1 s resolution
  const all = await call('POST', '/api/v1/auth/logout-all', { token: dev1.json.data.accessToken });
  const d1 = await call('GET', '/api/v1/users/me', { token: dev1.json.data.accessToken });
  const d2 = await call('GET', '/api/v1/users/me', { token: dev2.json.data.accessToken });
  const d2r = await call('POST', '/api/v1/auth/refresh', { body: { refreshToken: dev2.json.data.refreshToken } });
  check('logout all devices', all.status === 204 && d1.status === 401 && d2.status === 401 && d2r.status === 401,
    `HTTP ${all.status} -> ${d1.status}/${d2.status}/${d2r.status}`);

  // fresh session for the data tests
  await sleep(1100);
  const l3 = await call('POST', '/api/v1/auth/login', { body: { email: A.email, password: A.password } });
  access = l3.json.data.accessToken;

  // ---- player profile
  const p0 = await call('GET', '/api/v1/players/me/profile', { token: access });
  check('profile create/read', p0.status === 200 && p0.json.data.revision === 1, `HTTP ${p0.status}`);
  const p1 = await call('PUT', '/api/v1/players/me/profile', { token: access, body: {
    baseRevision: 1, avatar: { facePreset: 'face_01', suitColor: '#e8edf2' }, settings: { 'graphics.preset': 'balanced' },
    progression: { level: 1 }, missions: [{ missionId: 'earth_command_power', status: 'in_progress' }],
    discoveries: ['earth.orbit'], unlocks: ['suit.standard'] } });
  check('profile update', p1.status === 200 && p1.json.data.revision === 2 && p1.json.data.avatar.facePreset === 'face_01', `HTTP ${p1.status}`);
  const pc = await call('PUT', '/api/v1/players/me/profile', { token: access, body: { baseRevision: 1, progression: { level: 0 } } });
  check('profile stale write rejected (409)', pc.status === 409 && pc.json.error.code === 'SAVE_CONFLICT', `HTTP ${pc.status}`);

  // ---- cloud saves
  const now = () => new Date().toISOString();
  const s1 = await call('PUT', '/api/v1/players/me/saves/0', { token: access, body: { baseRevision: 0, payload: JSON.stringify({ schema: 1, mission: 'earth_command', v: 1 }), clientSavedAt: now(), deviceLabel: 'Smoke' } });
  check('cloud-save create', s1.status === 200 && s1.json.data.revision === 1, `HTTP ${s1.status}`);
  const g1 = await call('GET', '/api/v1/players/me/saves/0', { token: access });
  check('cloud-save read', g1.status === 200 && JSON.parse(g1.json.data.payload).v === 1, `HTTP ${g1.status}`);
  const s2 = await call('PUT', '/api/v1/players/me/saves/0', { token: access, body: { baseRevision: 1, payload: JSON.stringify({ schema: 1, mission: 'earth_command', v: 2 }), clientSavedAt: now() } });
  check('cloud-save update', s2.status === 200 && s2.json.data.revision === 2, `HTTP ${s2.status}`);
  const s3 = await call('PUT', '/api/v1/players/me/saves/0', { token: access, body: { baseRevision: 1, payload: JSON.stringify({ v: 'stale' }), clientSavedAt: now() } });
  const g2 = await call('GET', '/api/v1/players/me/saves/0', { token: access });
  check('newer save protected (409, unchanged)', s3.status === 409 && s3.json.error.details.server.revision === 2
    && JSON.parse(g2.json.data.payload).v === 2, `HTTP ${s3.status}`);
  const list = await call('GET', '/api/v1/players/me/saves', { token: access });
  check('cloud-save list metadata', list.status === 200 && list.json.data.length === 1 && !('payload' in list.json.data[0]), `HTTP ${list.status}`);

  // ---- account deletion (in-app)
  const delWrong = await call('DELETE', '/api/v1/users/me', { token: access, body: { password: 'wrong-password-123', confirmation: 'DELETE' } });
  const del = await call('DELETE', '/api/v1/users/me', { token: access, body: { password: A.password, confirmation: 'DELETE' } });
  const afterDel = await call('POST', '/api/v1/auth/login', { body: { email: A.email, password: A.password } });
  const meAfter = await call('GET', '/api/v1/players/me/saves', { token: access });
  check('account deletion (in-app)', delWrong.status === 401 && del.status === 200 && del.json.data.deleted === true
    && afterDel.status === 401 && meAfter.status === 401, `HTTP ${delWrong.status}/${del.status} -> ${afterDel.status}/${meAfter.status}`);

  // ---- public account-deletion page + web flow
  const page = await fetch(`${BASE}/account/delete`, { signal: AbortSignal.timeout(30000) });
  const html = await page.text();
  const csp = page.headers.get('content-security-policy') || '';
  check('public deletion page (HTTPS, CSP, HSTS)', page.status === 200 && page.url.startsWith('https://')
    && html.includes('Delete your ODYSSEY account') && csp.includes("default-src 'none'")
    && Boolean(page.headers.get('strict-transport-security')), `HTTP ${page.status}`);
  const B = { email: `smoke-b-${rand()}@example.com`, password: password() };
  const regB = await call('POST', '/api/v1/auth/register', { body: { email: B.email, password: B.password, displayName: 'Smoke B' } });
  await call('PUT', '/api/v1/players/me/saves/1', { token: regB.json.data.accessToken, body: { baseRevision: 0, payload: '{"b":1}', clientSavedAt: now() } });
  const web = await call('POST', '/api/v1/auth/delete-account', { body: { email: B.email, password: B.password, confirmation: 'DELETE' } });
  const loginB = await call('POST', '/api/v1/auth/login', { body: { email: B.email, password: B.password } });
  check('account deletion (public web flow)', regB.status === 201 && web.status === 200 && web.json.data.deleted === true && loginB.status === 401,
    `HTTP ${web.status} -> login ${loginB.status}`);

  const failed = results.filter((r) => !r.ok).length;
  console.log(`\n${results.length - failed}/${results.length} checks passed against ${BASE}`);
  return failed ? 1 : 0;
}

main().then((code) => process.exit(code)).catch((err) => {
  console.error(`smoke test aborted: ${err.message}`);
  process.exit(1);
});
