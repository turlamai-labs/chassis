/**
 * @file main.c
 * @module Test
 * @brief Runner that executes every test list of the host unit tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"

/** Test list of test_ethif.c. */
extern const Test_Entry Test_Entries_EthIf[];
extern const unsigned int Test_EntryCount_EthIf;
/** Test list of test_tcpip.c. */
extern const Test_Entry Test_Entries_TcpIp[];
extern const unsigned int Test_EntryCount_TcpIp;

/** Test list of test_crc.c. */
extern const Test_Entry Test_Entries_Crc[];
extern const unsigned int Test_EntryCount_Crc;

/** Test list of test_pdur.c. */
extern const Test_Entry Test_Entries_PduR[];
extern const unsigned int Test_EntryCount_PduR;

/** Test list of test_canif.c. */
extern const Test_Entry Test_Entries_CanIf[];
extern const unsigned int Test_EntryCount_CanIf;

/** Test list of test_cantp.c. */
extern const Test_Entry Test_Entries_CanTp[];
extern const unsigned int Test_EntryCount_CanTp;

/** Test list of test_det.c. */
extern const Test_Entry Test_Entries_Det[];
extern const unsigned int Test_EntryCount_Det;

/** Test list of test_mem.c. */
extern const Test_Entry Test_Entries_Mem[];
extern const unsigned int Test_EntryCount_Mem;

extern const Test_Entry Test_Entries_Dem[];
extern const unsigned int Test_EntryCount_Dem;

/** Test list of test_crypto.c. */
extern const Test_Entry Test_Entries_Crypto[];
extern const unsigned int Test_EntryCount_Crypto;

/** Test list of test_bridge.c (POSIX only: the host UDP transport needs poll and the BSD socket structures). */
#if !defined(_WIN32)
extern const Test_Entry Test_Entries_Bridge[];
extern const unsigned int Test_EntryCount_Bridge;
#endif

/** Test list of test_os.c. */
extern const Test_Entry Test_Entries_Os[];
extern const unsigned int Test_EntryCount_Os;

/** Test list of test_com.c. */
extern const Test_Entry Test_Entries_Com[];
extern const unsigned int Test_EntryCount_Com;

/** Test list of test_ethtsyn.c. */
extern const Test_Entry Test_Entries_EthTSyn[];
extern const unsigned int Test_EntryCount_EthTSyn;

/** Test list of test_fim.c. */
extern const Test_Entry Test_Entries_FiM[];
extern const unsigned int Test_EntryCount_FiM;

/** Test list of test_wdgm.c. */
extern const Test_Entry Test_Entries_WdgM[];
extern const unsigned int Test_EntryCount_WdgM;

/** Test list of test_cannm.c. */
extern const Test_Entry Test_Entries_CanNm[];
extern const unsigned int Test_EntryCount_CanNm;

/** Test list of test_stbm.c. */
extern const Test_Entry Test_Entries_StbM[];
extern const unsigned int Test_EntryCount_StbM;

/** Test list of test_idsm.c. */
extern const Test_Entry Test_Entries_IdsM[];
extern const unsigned int Test_EntryCount_IdsM;

/** Test list of test_fbl.c. */
extern const Test_Entry Test_Entries_Fbl[];
extern const unsigned int Test_EntryCount_Fbl;

/**
 * @brief Run every case of one test list.
 * @param[in] entries The test cases.
 * @param[in] count Number of test cases.
 * @return void
 */
static void run_list(const Test_Entry * entries, unsigned int count)
{
    unsigned int index;

    for (index = 0U; index < count; index++)
    {
        (void)printf("- %s\n", entries[index].Name);
        entries[index].Case();
    }
}

int main(void)
{
    run_list(Test_Entries_Crc, Test_EntryCount_Crc);
    run_list(Test_Entries_Det, Test_EntryCount_Det);
    run_list(Test_Entries_PduR, Test_EntryCount_PduR);
    run_list(Test_Entries_EthIf, Test_EntryCount_EthIf);
    run_list(Test_Entries_TcpIp, Test_EntryCount_TcpIp);
    run_list(Test_Entries_CanIf, Test_EntryCount_CanIf);
    run_list(Test_Entries_CanTp, Test_EntryCount_CanTp);
    run_list(Test_Entries_Dem, Test_EntryCount_Dem);
    run_list(Test_Entries_Mem, Test_EntryCount_Mem);
    run_list(Test_Entries_Crypto, Test_EntryCount_Crypto);
#if !defined(_WIN32)
    run_list(Test_Entries_Bridge, Test_EntryCount_Bridge);
#endif
    run_list(Test_Entries_Os, Test_EntryCount_Os);
    run_list(Test_Entries_Com, Test_EntryCount_Com);
    run_list(Test_Entries_StbM, Test_EntryCount_StbM);
    run_list(Test_Entries_CanNm, Test_EntryCount_CanNm);
    run_list(Test_Entries_WdgM, Test_EntryCount_WdgM);
    run_list(Test_Entries_FiM, Test_EntryCount_FiM);
    run_list(Test_Entries_EthTSyn, Test_EntryCount_EthTSyn);
    run_list(Test_Entries_IdsM, Test_EntryCount_IdsM);
    run_list(Test_Entries_Fbl, Test_EntryCount_Fbl);

    return (Test_Summary() == 0) ? 0 : 1;
}
