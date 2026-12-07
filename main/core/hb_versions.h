#pragma once

// Versions that make a finding reproducible. A detection is only as good as the
// rules and the parser that produced it, so both are recorded with every
// artifact. Bump them by hand when a threshold or a parser changes; the evidence
// package is then able to say which build saw what.
#define HB_RULES_VERSION   "rules-1"
#define HB_PARSER_VERSION  "parser-1"
#define HB_FW_VERSION      "0.4.0-dev"
