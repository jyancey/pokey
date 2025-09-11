/* Declarations for test entry points used by test_runner.c
 *
 * Copyright (C) 2025 John Yancey
 */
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
int run_ponder_test(void);
int run_integration_ponder_test(void);
int run_search_helpers_test(void);
int run_uci_test(void);
int run_mcts_test(void);
int run_mcts_deadline_test(void);
int run_move_list_allocator_test(void);
int run_move_list_realloc_test(void);
int run_move_list_dealloc_test(void);
int run_attack_test(void);
int run_uci_move_roundtrip_test(void);
int run_fen_extra_test(void);
int run_board_copy_to_globals_test(void);
int run_order_moves_test(void);
int run_book_test(void);
int run_transposition_test(void);
int run_phase_aware_scoring_test(void);
int run_phase_helpers_test(void);
int run_material_balance_test(void);
int run_phase_thresholds_test(void);

#endif /* TEST_DECLS_H */
