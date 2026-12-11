# mesh_list_check: also count the nulls already in each list when the job starts (which list, and before the job or
# during it: kMeshNull's skips minus these = nulls that appeared while the job ran).
P = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src/mod/session2/guest_s3.cpp'
s = open(P, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'


def rep(a, b):
    global s
    a2, b2 = a.replace('\n', nl), b.replace('\n', nl)
    assert s.count(a2) == 1, (a[:90], s.count(a2))
    s = s.replace(a2, b2)


rep('''std::atomic<uint64_t> c_mesh_runs{0}, c_mesh_invalid{0}, c_mesh_last_bad{0};''',
    '''std::atomic<uint64_t> c_mesh_runs{0}, c_mesh_invalid{0}, c_mesh_last_bad{0}, c_mesh_start_null[2] = {};''')
rep('''void check_mesh_slot(uintptr_t slot) noexcept {
    uintptr_t node = 0, vt = 0;
    if (!game::fast_read(slot, &node, sizeof node) || !node) return;''',
    '''void check_mesh_slot(uintptr_t slot, int list) noexcept {
    uintptr_t node = 0, vt = 0;
    if (!game::fast_read(slot, &node, sizeof node)) return;
    if (!node) {
        c_mesh_start_null[list].fetch_add(1, std::memory_order_relaxed);
        return;
    }''')
rep('''        for (uint32_t i = 0; i < n; ++i) check_mesh_slot(a + static_cast<uintptr_t>(i) * 16 + 8);''',
    '''        for (uint32_t i = 0; i < n; ++i) check_mesh_slot(a + static_cast<uintptr_t>(i) * 16 + 8, 0);''')
rep('''        for (uint32_t i = 0; i < n; ++i) check_mesh_slot(a + static_cast<uintptr_t>(i) * 8);''',
    '''        for (uint32_t i = 0; i < n; ++i) check_mesh_slot(a + static_cast<uintptr_t>(i) * 8, 1);''')
rep('''"null skips {} | mesh list null skips {} | mesh list check runs {} bad nulled {}",''',
    '''"null skips {} | mesh list null skips {} | mesh list check runs {} bad nulled {} nulls at the job's start {} / {}",''')
rep('''                       c_comp_null.load(), c_mesh_null.load(), c_mesh_runs.load(), c_mesh_invalid.load());''',
    '''                       c_comp_null.load(), c_mesh_null.load(), c_mesh_runs.load(), c_mesh_invalid.load(),
                       c_mesh_start_null[0].load(), c_mesh_start_null[1].load());''')
open(P, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('guest_s3.cpp: start nulls counted', repr(nl))
