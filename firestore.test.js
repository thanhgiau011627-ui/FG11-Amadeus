const {
  initializeTestEnvironment,
  assertFails,
  assertSucceeds,
} = require("@firebase/rules-unit-testing");
const { test, before, after, beforeEach } = require("node:test");
const fs = require("node:fs");

let testEnv;
const PROJECT_ID = process.env.GCP_PROJECT || "demo-no-project";
const ALICE_UID = "alice_summoner_01";
const BOB_UID = "bob_summoner_02";

const [emulatorHost, emulatorPortStr] = (
  process.env.FIRESTORE_EMULATOR_HOST || "127.0.0.1:8085"
).split(":");
const emulatorPort = parseInt(emulatorPortStr, 10);

function validProfilePayload(uid, now) {
  return {
    userId: uid,
    displayName: "Hououin Kyouma",
    tokens: 3200,
    shards: 10,
    pityCount: 0,
    totalPulls: 0,
    arenaWins: 0,
    collectorPower: 0,
    dailyStreak: 1,
    lastDailyEpochDay: 20400,
    activePersonaId: "kurisu",
    wallpaperId: "default",
    ownedCounts: {},
    masteryStars: {},
    activeDeckIds: [],
    claimedQuestIds: [],
    unlockedWallpapers: ["default"],
    createdAt: now,
    updatedAt: now,
  };
}

before(async () => {
  const rules = fs.readFileSync("./firestore.rules", "utf8");
  testEnv = await initializeTestEnvironment({
    projectId: PROJECT_ID,
    firestore: {
      rules,
      host: emulatorHost,
      port: emulatorPort,
    },
  });
});

after(async () => {
  if (testEnv) await testEnv.cleanup();
});

beforeEach(async () => {
  if (testEnv) await testEnv.clearFirestore();
});

test("Unauthenticated users are denied across all collections", async () => {
  const unauthDb = testEnv.unauthenticatedContext().firestore();
  const now = new Date(Date.now() - 1000);
  await assertFails(unauthDb.collection("users").doc(ALICE_UID).get());
  await assertFails(
    unauthDb.collection("users").doc(ALICE_UID).set(validProfilePayload(ALICE_UID, now))
  );
  await assertFails(
    unauthDb.collection("leaderboard").where("visibility", "==", "public").get()
  );
});

test("Authenticated owner can create and partially update PlayerProfile; shadow/ghost fields rejected", async () => {
  const aliceDb = testEnv.authenticatedContext(ALICE_UID).firestore();
  const created = new Date(Date.now() - 5000);

  await assertSucceeds(
    aliceDb.collection("users").doc(ALICE_UID).set(validProfilePayload(ALICE_UID, created))
  );

  await assertSucceeds(
    aliceDb.collection("users").doc(ALICE_UID).update({
      tokens: 3000,
      pityCount: 1,
      totalPulls: 1,
      ownedCounts: { "37": 1 },
      masteryStars: { "37": 1 },
      collectorPower: 500,
      updatedAt: new Date(Date.now() - 1000),
    })
  );

  // Reject ghost field
  await assertFails(
    aliceDb.collection("users").doc(ALICE_UID).update({
      tokens: 999999,
      isAdmin: true,
      updatedAt: new Date(Date.now() - 500),
    })
  );

  // Reject immutable createdAt overwrite
  await assertFails(
    aliceDb.collection("users").doc(ALICE_UID).update({
      createdAt: new Date(Date.now() - 500),
      updatedAt: new Date(Date.now() - 500),
    })
  );
});

test("Cross-user isolation on users/{uid}, pullHistory, and trials", async () => {
  const created = new Date(Date.now() - 10000);
  await testEnv.withSecurityRulesDisabled(async (ctx) => {
    await ctx.firestore().collection("users").doc(BOB_UID).set(validProfilePayload(BOB_UID, created));
  });

  const aliceDb = testEnv.authenticatedContext(ALICE_UID).firestore();
  await assertFails(aliceDb.collection("users").doc(BOB_UID).get());
  await assertFails(
    aliceDb.collection("users").doc(BOB_UID).collection("pullHistory").get()
  );
  await assertFails(
    aliceDb.collection("users").doc(BOB_UID).collection("trials").doc("t1").set({
      bossId: "kurisu_trial",
      bossName: "Makise Kurisu",
      playedCardId: 1,
      defenseArg: "Science!",
      aiVerdict: "Impressive logic.",
      personaId: "kurisu",
      score: 88,
      victory: true,
      tokensEarned: 150,
      createdAt: created,
    })
  );
});

test("PullHistory & Trials enforce valid bounds and append-only immutability", async () => {
  const aliceDb = testEnv.authenticatedContext(ALICE_UID).firestore();
  const now = new Date(Date.now() - 1000);

  await assertSucceeds(
    aliceDb.collection("users").doc(ALICE_UID).collection("pullHistory").doc("pull_1").set({
      cardId: 37,
      cardTopic: "Đồ án tốt nghiệp tối thượng",
      rarityLabel: "UR",
      bannerKey: "rateup",
      firstDiscovery: true,
      createdAt: now,
    })
  );

  await assertFails(
    aliceDb.collection("users").doc(ALICE_UID).collection("pullHistory").doc("pull_1").update({
      rarityLabel: "N",
    })
  );

  await assertSucceeds(
    aliceDb.collection("users").doc(ALICE_UID).collection("trials").doc("trial_1").set({
      bossId: "okabe_trial",
      bossName: "Hououin Kyouma",
      playedCardId: 37,
      defenseArg: "Mad scientist check",
      aiVerdict: "Valid scientific thesis!",
      personaId: "kurisu",
      score: 92,
      victory: true,
      tokensEarned: 180,
      createdAt: now,
    })
  );
});

test("Leaderboard enforces public visibility query parity and owner-only writes", async () => {
  const aliceDb = testEnv.authenticatedContext(ALICE_UID).firestore();
  const bobDb = testEnv.authenticatedContext(BOB_UID).firestore();
  const now = new Date(Date.now() - 2000);

  await assertSucceeds(
    aliceDb.collection("leaderboard").doc(ALICE_UID).set({
      userId: ALICE_UID,
      visibility: "public",
      displayName: "Lab Mem 001",
      collectorPower: 1450,
      uniqueCards: 12,
      arenaWins: 3,
      signatureCardId: 37,
      createdAt: now,
      updatedAt: now,
    })
  );

  // Query aligned with Kotlin GameRepository
  await assertSucceeds(
    bobDb.collection("leaderboard").where("visibility", "==", "public").get()
  );

  // Unfiltered list query fails
  await assertFails(bobDb.collection("leaderboard").get());

  // Cross-user tamper fails
  await assertFails(
    bobDb.collection("leaderboard").doc(ALICE_UID).update({
      collectorPower: 0,
      updatedAt: new Date(Date.now() - 500),
    })
  );
});
