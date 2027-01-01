export module low_high_tests;

/**
 * @brief Registers the low/high intensity target tests with the shared test
 *        registry.
 *
 * Covers the low and high target spinboxes (population from differing
 * targets, the high-never-below-low coupling, the differing-targets flag),
 * the sub-interval panels (add with defaults, both targets stored on edit, the
 * coupling between the two targets, unit conversion, removal, and the rebuild
 * from data on re-selection),
 * the WorkoutView's low-to-high band (zone-split segment calculation and the
 * per-zone translucent rendering across power zones), the band's hit area,
 * and the save guard for formats that cannot store low/high pairs (the
 * question dialog, its three answers, and the collapse-and-save outcomes).
 *
 * @post All suite tests are registered under their names in
 *       testing::Registry::instance(), so a subsequent test run executes them.
 */
export void registerLowHighTests ();