"""Which source files have open port items (judge / heads SHAPE + NOT FOUND / midsites) and which helper group owns
them; prints the files no group owns."""
import re

G = {
    'G1': 'trade_probe shop_probe shop_guest lootr user2_funnels guest_x_interaction knowledge_grant interaction_share '
          'ai_handoff shop_trade_probe',
    'G2': 'user2_stages user2_stages_logic stage_lookup_logic observer_milestone observer_stage observer_seq_copy story_gate '
          'scene_level_share scene_level_share_logic owner_fanout_writers guest_sched_load guest guest_seq_route '
          'guest_seq_restore stage_candidate_guard scene_req_guard user2_shops user2_shops_logic merchant_unhide '
          'world_anchor world_anchor_logic guest_seq_route_logic guest_seq_present',
    'G3': 'remote_motion remote_motion_logic mount_sync mount_sync_logic fast_travel fast_travel_logic far_travel '
          'guest_reload_wait guest_save_host guest_save_logic guest_s3 child_hold clock_gate damage_range identity_fix '
          'remote_interp remote_interp_logic docked_gimmicks docked_gimmicks_logic frame_probe handle_guard ride_filter '
          'horse_follow attach_follow weather_sync offsets_s2 offsets',
    'OFF': 'horse_diag host_scene_diag guest_actor_diag npc_action_probe identity_probe companion_probe',
}
own = {}
for g, names in G.items():
    for n in names.split():
        own[n] = g
files = {}
for fn, pat in (('judge_native.txt', r'(src/mod/[\w/]+\.(?:cpp|h)):\d+'),
                ('heads_native.txt', r'(src/mod/[\w/]+\.(?:cpp|h)):\d+'),
                ('midsites_native.txt', r'== .*?((?:session2|net|game)/[\w/]+\.(?:cpp|h)):\d+')):
    for line in open(fn, encoding='utf-8', errors='replace'):
        if fn == 'heads_native.txt' and not ('SHAPE' in line or line.startswith('   src')):
            continue
        for m in re.finditer(pat, line):
            f = m.group(1)
            files.setdefault(f, set()).add(fn.split('_')[0])
unowned = []
for f in sorted(files):
    base = f.rsplit('/', 1)[-1].rsplit('.', 1)[0]
    if base not in own:
        unowned.append((f, sorted(files[f])))
for f, k in unowned:
    print('UNOWNED', f, k)
print(len(files), 'files with items;', len(unowned), 'unowned')
