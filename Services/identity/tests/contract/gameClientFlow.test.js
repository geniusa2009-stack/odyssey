'use strict';

/**
 * Contract test for the Unreal game client (UOdysseyAccountSubsystem): the exact
 * request/response shapes and the full session lifecycle it relies on.
 *   register -> login -> profile -> save -> refresh -> logout -> re-login
 *   -> load cloud save -> delete account
 */

const request = require('supertest');
const createApp = require('../../src/app');

const app = createApp();
const PASSWORD = 'CorrectHorseBattery1';
const bearer = (t) => ({ Authorization: `Bearer ${t}` });

test('full game-client session lifecycle', async () => {
  const email = `client-${Date.now()}@example.com`;

  // register: { data: { user: { id, email, displayName, role }, accessToken, refreshToken } }
  const reg = await request(app).post('/api/v1/auth/register').send({ email, password: PASSWORD, displayName: 'Cmdr Vega' });
  expect(reg.status).toBe(201);
  expect(reg.body.success).toBe(true);
  expect(Object.keys(reg.body.data).sort()).toEqual(['accessToken', 'refreshToken', 'user']);
  expect(reg.body.data.user).toEqual({ id: expect.any(String), email, displayName: 'Cmdr Vega', role: 'player' });

  // login (a second session)
  const login = await request(app).post('/api/v1/auth/login').send({ email, password: PASSWORD });
  expect(login.status).toBe(200);
  let { accessToken, refreshToken } = login.body.data;

  // profile: created on first read, revision 1
  const p = await request(app).get('/api/v1/players/me/profile').set(bearer(accessToken));
  expect(p.body.data).toMatchObject({ revision: 1, avatar: {}, settings: {}, progression: {}, missions: [], discoveries: [], unlocks: [] });
  const pu = await request(app).put('/api/v1/players/me/profile').set(bearer(accessToken))
    .send({ baseRevision: 1, avatar: { facePreset: 'face_01', hairColor: '#2b2f36' }, settings: { 'graphics.preset': 'balanced', 'controls.invertY': false } });
  expect(pu.body.data.revision).toBe(2);

  // save slot 0 (game save JSON with schema version)
  const payload = JSON.stringify({ schemaVersion: 1, currentMission: 'earth_command_power', discoveries: ['earth.orbit'], unlocks: [], avatar: { facePreset: 'face_01' } });
  const put = await request(app).put('/api/v1/players/me/saves/0').set(bearer(accessToken))
    .send({ baseRevision: 0, payload, clientSavedAt: new Date().toISOString(), deviceLabel: 'Android', gameVersion: '1.0.0' });
  expect(put.status).toBe(200);
  expect(put.body.data).toMatchObject({ slot: 0, revision: 1, sizeBytes: Buffer.byteLength(payload), deviceLabel: 'Android', gameVersion: '1.0.0' });
  expect(put.body.data.sha256).toMatch(/^[0-9a-f]{64}$/);

  // refresh rotates both tokens
  const ref = await request(app).post('/api/v1/auth/refresh').send({ refreshToken });
  expect(ref.status).toBe(200);
  expect(ref.body.data.refreshToken).not.toBe(refreshToken);
  ({ accessToken, refreshToken } = ref.body.data);

  // logout ends this session
  expect((await request(app).post('/api/v1/auth/logout').send({ refreshToken })).status).toBe(204);
  expect((await request(app).post('/api/v1/auth/refresh').send({ refreshToken })).status).toBe(401);

  // re-login and load the cloud save back
  const again = await request(app).post('/api/v1/auth/login').send({ email, password: PASSWORD });
  const token = again.body.data.accessToken;
  const meta = await request(app).get('/api/v1/players/me/saves').set(bearer(token));
  expect(meta.body.data).toHaveLength(1);
  const loaded = await request(app).get('/api/v1/players/me/saves/0').set(bearer(token));
  expect(loaded.body.data.payload).toBe(payload);
  expect(loaded.body.data.revision).toBe(1);

  // error envelope the client parses: { success:false, error:{ code, message, details? } }
  const conflict = await request(app).put('/api/v1/players/me/saves/0').set(bearer(token))
    .send({ baseRevision: 0, payload: '{}', clientSavedAt: new Date().toISOString() });
  expect(conflict.status).toBe(409);
  expect(conflict.body.success).toBe(false);
  expect(conflict.body.error).toMatchObject({ code: 'SAVE_CONFLICT', message: expect.any(String) });
  expect(conflict.body.error.details.server).toMatchObject({ slot: 0, revision: 1 });

  // delete account
  const del = await request(app).delete('/api/v1/users/me').set(bearer(token)).send({ password: PASSWORD, confirmation: 'DELETE' });
  expect(del.body.data).toEqual({ deleted: true, pending: false });
  expect((await request(app).post('/api/v1/auth/login').send({ email, password: PASSWORD })).status).toBe(401);
});
