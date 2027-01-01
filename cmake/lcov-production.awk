# Fallback for llvm-cov builds without --include-filename-regex (added in
# LLVM 23, PR 175779; older llvm-cov, e.g. the LLVM 21 on the CI runners,
# rejects the option on both export and report). cmake/coverage.cmake uses
# this script to derive the production-only coverage artifacts from the
# full lcov export instead, so both toolchains produce the same artifacts.
#
# Input:   the full lcov file on stdin.
# Outputs: -v filtered_out=<file> receives the production lcov records
#          verbatim; stdout receives a per-file line/function coverage
#          summary with a total row (the text report).
#
# A record is production when its SF: path is <prefix><name>, where
# -v prefix=<dir>/src/ and <name> carries no path separator and ends in
# .cpp or .cppm. This mirrors llvm-cov's --include-filename-regex
# 'src/[^/]+\.(cppm|cpp)$' (substring match), so src/tests/ and external/
# records are excluded.
#
# POSIX awk only (gawk and mawk compatible).

BEGIN {
  in_record = 0
  keep = 0
  total_lines_found = 0
  total_lines_hit = 0
  total_functions_found = 0
  total_functions_hit = 0
  printf "%-30s %12s %10s %8s %16s %14s %8s\n",
         "Filename", "Lines Found", "Lines Hit", "Coverage",
         "Functions Found", "Functions Hit", "Coverage"
  printf "--------------------------------------------------------------------------------------------\n"
}

# Record start: llvm-cov's lcov export begins every record with SF: (no
# TN: lines); tolerate TN: as an alternative start.
/^TN:/ || /^SF:/ {
  if (in_record)
    flush_record()
  in_record = 1
  record_buffer = $0
  record_lines_found = 0
  record_lines_hit = 0
  record_functions_found = 0
  record_functions_hit = 0
  record_name = ""
  if ($0 ~ /^SF:/)
    classify_source(substr($0, 4))
  next
}

/^end_of_record/ {
  record_buffer = record_buffer "\n" $0
  flush_record()
  in_record = 0
  next
}

{
  if (!in_record)
    next
  record_buffer = record_buffer "\n" $0
  if (!keep)
    next
  if ($0 ~ /^LF:/)
    record_lines_found = substr($0, 4) + 0
  else if ($0 ~ /^LH:/)
    record_lines_hit = substr($0, 4) + 0
  else if ($0 ~ /^FNF:/)
    record_functions_found = substr($0, 5) + 0
  else if ($0 ~ /^FNH:/)
    record_functions_hit = substr($0, 5) + 0
}

# Marks the current record as production when its source path is a
# top-level src/*.cpp or src/*.cppm file.
function classify_source(path,   remainder) {
  keep = 0
  if (substr(path, 1, length(prefix)) != prefix)
    return
  remainder = substr(path, length(prefix) + 1)
  if (index(remainder, "/") != 0)
    return
  if (remainder ~ /\.(cpp|cppm)$/)
    keep = 1
  record_name = remainder
}

# Writes a kept record to the filtered lcov file and its summary row to
# stdout; dropped records contribute nothing.
function flush_record(   line_percentage, function_percentage) {
  if (!keep)
    return
  print record_buffer > filtered_out
  line_percentage = percentage(record_lines_hit, record_lines_found)
  function_percentage = percentage(record_functions_hit, record_functions_found)
  printf "%-30s %12d %10d %8s %16d %14d %8s\n",
         record_name, record_lines_found, record_lines_hit, line_percentage,
         record_functions_found, record_functions_hit, function_percentage
  total_lines_found += record_lines_found
  total_lines_hit += record_lines_hit
  total_functions_found += record_functions_found
  total_functions_hit += record_functions_hit
}

function percentage(hit, found) {
  return found > 0 ? sprintf("%.2f%%", hit * 100 / found) : "100.00%"
}

END {
  if (in_record)
    flush_record()
  printf "%-30s %12d %10d %8s %16d %14d %8s\n",
         "Total", total_lines_found, total_lines_hit,
         percentage(total_lines_hit, total_lines_found),
         total_functions_found, total_functions_hit,
         percentage(total_functions_hit, total_functions_found)
}