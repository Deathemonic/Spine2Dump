#ifndef SPINE2DUMP_CLI_PARSER_H
#define SPINE2DUMP_CLI_PARSER_H

#include "shared/types.h"

typedef enum {
    CLI_PARSE_ERROR = -1,
    CLI_PARSE_OK = 0,
    CLI_PARSE_HELP = 1
} CliParseResult;

bool cli_verbose(int argc, char** argv);
void cli_print_root_help(void);
CliParseResult cli_parse_inspect(int argc, char** argv, const char** input_dir);
CliParseResult cli_parse_dump(int argc, char** argv, DumpOptions* options);

#endif
