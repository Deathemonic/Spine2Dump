#include <stdlib.h>
#include <string.h>

#include <zf_log/zf_log.h>

#include "cli/parser.h"
#include "output/encoder.h"
#include "spine/backend.h"
#include "utils/log.h"

int main(int argc, char** argv) {
    bool verbose = cli_verbose(argc, argv);
    log_setup(verbose);
    media_encoder_set_verbose(verbose);

    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        cli_print_root_help();
        return argc < 2 ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    CliParseResult parsed;
    if (strcmp(argv[1], "inspect") == 0) {
        const char* input;
        parsed = cli_parse_inspect(argc - 1, argv + 1, &input);
        if (parsed == CLI_PARSE_OK) {
            return spine_inspect(input) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
        }
    } else if (strcmp(argv[1], "dump") == 0) {
        DumpOptions options;
        parsed = cli_parse_dump(argc - 1, argv + 1, &options);
        if (parsed == CLI_PARSE_OK) {
            return spine_dump(&options) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
        }
    } else {
        ZF_LOGE("Unknown command: %s", argv[1]);
        cli_print_root_help();
        return EXIT_FAILURE;
    }

    return parsed == CLI_PARSE_HELP ? EXIT_SUCCESS : EXIT_FAILURE;
}
