/* Declarations for test entry points used by test_runner.c */
#ifndef TEST_DECLS_H
#define TEST_DECLS_H

int run_legal_test(void);
int run_extended_test(void);
int run_precise_test(void);
int run_extra_precise_test(void);
int run_make_unmake_test(void);
int run_board_test(void);
int run_copy_into_engine_board_test(void);
int run_castling_rights_test(void);
int run_fen_malformed_test(void);
int run_ponder_tests(void);
int run_integration_ponder(void);
int run_search_helpers_tests(void);
int run_uci_tests(void);
int run_mcts_tests(void);
int run_move_list_allocator_test(void);
int run_move_list_realloc_test(void);
int run_move_list_dealloc_test(void);
int run_attack_test(void);
int run_uci_move_roundtrip_tests(void);
int run_fen_extra_test(void);
int run_board_copy_to_globals_test(void);

#endif /* TEST_DECLS_H */
