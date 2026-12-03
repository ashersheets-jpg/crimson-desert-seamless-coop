#pragma once
// The on-demand gimmick tug of war (Co-op+ 2026-12-03; PROGRESS 11:29 cs153q, 11:58 cs153s; the pure logic:
// ondemand_owner_logic.h), HOST only: [session2] ondemand_owner = 0 (default: nothing installed) | probe | 1.
//
// Each player's client asks the server to unspawn (SceneLevelOnDemandGimmickUnspawnReq 2444) on-demand gimmicks the
// OTHER player's client spawned (2481), and the server obeys: the object is destroyed and spawned again by the first
// client, over and over (cs153q: 41 of 86 ids, up to 16 flips each; a fishing spot's summoner reset, trees and windows
// duplicated or flickering). The server keeps no owner per object, so this module keeps one:
//   R  a mid hook at the entry of the server's UpdateOnDemandGimmickAck writer 0x2DC1C50 (called only by the spawn
//      worker 0x2C05D20, flag 1, and the unspawn worker 0x2C06740, flag 0; rcx = the requester's character actor,
//      r8 = &flag, r9 = &{16-byte ids, count}): flag 1 -> each id's owner := the requester's character key [rcx+0x60]
//      (a one-id request only: a multi-id spawn Ack lists the whole request, skipped ids too); flag 0 -> each id
//      unspawned.
//   S  a mid hook in the unspawn worker's key loop at 0x2C06939 (after 0x1A94B00 found the key's on-demand object;
//      rdi = its 16-byte id, [rsp+0x68] = found, [rbp+0x420] = the requester): when the other player owns the id,
//      probe: counted '[would skip]'; 1: this key is skipped through the worker's own "group still in use" exit
//      0x2C06A56 (the lookup result destroyed, the actor handle released, the next key; r12 := r13+8 as on that
//      path): no unspawn, no Ack for that id. Keys whose object is not found keep the game's error path.
//      The redirect reuses only that exit's cleanup tail (natively it comes after the id was queued for the Ack and
//      left its group's in-use set); an independent review (2026-12-03) walked every register and slot read after it
//      against the native paths. If every key of a 2444 is skipped, its Ack carries no id (the game's own path for an
//      empty 2444).
// The table follows user 2 (its ids forgotten when its character key changes or it leaves); with no user 2 every
// unspawn passes. Both hooks run on the server's thread only (its 2481 / 2444 handlers; checked: a call on another
// thread only counts); a summary every 60 s from its own thread.

#include <string>

namespace cdmp::session2 {

// From session2's install (host, create_session=1), once. Starts its thread (it waits for the game's code, verifies
// every site, then hooks). 0: nothing at all. guest: never anything (a line if the key is set).
void ondemand_owner_start(const std::string& raw, bool guest);
// The server instance was replaced: every owner forgotten (server.cpp; any thread: done on the server's next hook).
void ondemand_owner_on_server_replaced() noexcept;

}  // namespace cdmp::session2
