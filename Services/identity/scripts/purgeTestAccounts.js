'use strict';

/**
 * scripts/purgeTestAccounts.js — `npm run accounts:purge-test`
 *
 * Lists (default) or deletes (--apply) leftover throwaway accounts created by the
 * automated checks: smoke-a-/smoke-b- (scripts/liveSmoke.js), unreal- (Unreal
 * Odyssey.Account.LiveFlow), idx- (jest). Only @example.com addresses with those
 * exact prefixes match; admin accounts never match. Every account found is removed
 * with all its player data, exactly like a user-requested deletion.
 *
 * Needs only MONGODB_URI (e.g. the Atlas URI from the Render dashboard, set in your
 * shell for this one command). It never issues tokens, so placeholder JWT secrets
 * are generated just to satisfy config validation.
 */

const crypto = require('crypto');

require('dotenv').config();
process.env.NODE_ENV = process.env.NODE_ENV || 'development';
for (const key of ['JWT_ACCESS_SECRET', 'JWT_REFRESH_SECRET']) {
  if (!process.env[key]) process.env[key] = crypto.randomBytes(32).toString('hex');
}

const { connectDB, disconnectDB } = require('../src/infrastructure/database/mongoose');
const { purgeTestAccounts } = require('../src/modules/users/accountDeletion.service');

async function main() {
  const apply = process.argv.includes('--apply');
  await connectDB();
  const r = await purgeTestAccounts({ apply });
  /* eslint-disable no-console */
  for (const u of r.matched) console.log(`[accounts] test account ${u.id} ${u.email}`);
  console.log(apply
    ? `[accounts] deleted ${r.deleted} of ${r.matched.length} test account(s)`
    : `[accounts] ${r.matched.length} test account(s) found (dry run; add --apply to delete)`);
  /* eslint-enable no-console */
  return 0;
}

main()
  .then(async (code) => { await disconnectDB(); process.exit(code); })
  .catch(async (err) => {
    // eslint-disable-next-line no-console
    console.error('[accounts] failed:', err.message);
    await disconnectDB().catch(() => {});
    process.exit(1);
  });
