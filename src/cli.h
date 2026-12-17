#ifndef DISCORDDIRECT_CLI_H
#define DISCORDDIRECT_CLI_H

/*
 * Handle DiscordDirect subcommands (update, test, status, version, help).
 * Returns -1 when argv does not contain a subcommand, otherwise the process
 * exit code to return from main().
 */
int cli_handle_command(int argc, char *argv[]);

void cli_print_help(void);

#endif
