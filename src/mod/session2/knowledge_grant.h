#pragma once
// Co-op+ 2026-11-16, B04 (the knowledge half: "knowledge learned by one counts for both"). [session2] knowledge_grant
// = 0 (default) | 1, HOST. The host's server learns a knowledge for a player in FUN 0x2E7C210 (3663; 3576 0x2E14C20,
// the end of every learn path: AcquireKnowledge's message 0x7FB, follow-learn, rewards). After it, when the learner
// is one of the two players' characters and its level of that knowledge rose, the OTHER player's character gets the
// same level through the game's own learn entry (the thunk 0x2E7E1F0, 3576 0x2E16BC0: it posts the learn to that
// actor, whose game sends its client the usual NormalLearnKnowledgeListAck). The other's level is read first, so the
// two never grant back and forth. Research: PROGRESS 2026-11-16 (the decomp agent's report). Nothing natively shares
// knowledge between players (ShareKnowledge* is NPC friendship).

#include <cstdint>
#include <string>

namespace cdmp::session2 {

// `test` ([session2] knowledge_grant_test, TEST ONLY, 0 in every shipped ini; 2026-12-02, B04 had no learn moment
// in any test save): 200 s after user 2's character is in the world (loaded), the HOST's character learns one knowledge
// through the same learn entry a talk or a book uses (from type 2, level 1), so the share above has a learn to act
// on. 1 = the first key of 0x0F9A..0x0FD2 (keys the game's own conditions ask, tcB66) that neither character has;
// any other value = that key. Once per run; log lines "KnowledgeGrant TEST: ...".
void knowledge_grant_start(bool on, bool guest, uint32_t test = 0);
std::string knowledge_grant_describe();  // "" when off
// ServerRunThread, before each packet (server.cpp): the test learn's timer. Returns at once unless the test is armed.
void knowledge_grant_server_tick() noexcept;

}  // namespace cdmp::session2
