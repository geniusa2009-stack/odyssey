'use strict';

/**
 * Production runs with Mongoose autoIndex off, so the service builds indexes itself
 * (ensureIndexes at boot). These indexes carry correctness, not just speed:
 * a missing unique (userId, slot) index let a stale "first save" (baseRevision 0)
 * be stored next to the existing one instead of returning 409 SAVE_CONFLICT.
 */

const request = require('supertest');
const createApp = require('../../src/app');
const { ensureIndexes, mongoose } = require('../../src/infrastructure/database/mongoose');

const app = createApp();

async function dropAllSecondaryIndexes() {
  for (const name of mongoose.modelNames()) {
    const coll = mongoose.model(name).collection;
    await coll.createIndex({ _id: 1 }).catch(() => {}); // make sure the collection exists
    await coll.dropIndexes();
  }
}

test('ensureIndexes rebuilds every model index after they were missing (production boot)', async () => {
  await dropAllSecondaryIndexes();
  const results = await ensureIndexes();
  expect(Object.values(results).every((v) => v === 'ok')).toBe(true);

  const saveIdx = await mongoose.model('CloudSave').collection.indexes();
  expect(saveIdx.some((i) => i.unique && i.key.userId === 1 && i.key.slot === 1)).toBe(true);
  const userIdx = await mongoose.model('User').collection.indexes();
  expect(userIdx.some((i) => i.unique && i.key.email === 1)).toBe(true);
  const tokenIdx = await mongoose.model('RefreshToken').collection.indexes();
  expect(tokenIdx.some((i) => i.key.expiresAt === 1 && i.expireAfterSeconds === 0)).toBe(true);

  const ready = await request(app).get('/health/ready');
  expect(ready.status).toBe(200);
  expect(ready.body.indexes).toBe('ok');
});

test('with indexes ensured, a stale first save into an occupied slot is a 409 conflict', async () => {
  await dropAllSecondaryIndexes();
  await ensureIndexes();
  const email = `idx-${Date.now()}@example.com`;
  const password = 'Index-test-Passw0rd!';
  const reg = await request(app).post('/api/v1/auth/register').send({ email, password, displayName: 'Index Test' });
  expect(reg.status).toBe(201);
  const auth = { Authorization: `Bearer ${reg.body.data.accessToken}` };
  const body = { baseRevision: 0, payload: '{"schemaVersion":1}', clientSavedAt: new Date().toISOString() };

  expect((await request(app).put('/api/v1/players/me/saves/0').set(auth).send(body)).status).toBe(200);
  const stale = await request(app).put('/api/v1/players/me/saves/0').set(auth).send(body);
  expect(stale.status).toBe(409);
  expect(stale.body.error.code).toBe('SAVE_CONFLICT');
  expect(stale.body.error.details.server).toMatchObject({ slot: 0, revision: 1 });
  expect(await mongoose.model('CloudSave').countDocuments({})).toBe(1);
});
