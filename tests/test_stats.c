#include "stats.h"

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIXTURE_REPO_COUNT = 23, REPOS_PER_QUERY = 20 };

static const char *repo_names[FIXTURE_REPO_COUNT] = {
    "prime_ext",
    "owned-01", "owned-02", "owned-03", "owned-04", "owned-05",
    "owned-06", "owned-07", "owned-08", "owned-09", "owned-10",
    "owned-11", "owned-12", "owned-13", "owned-14", "owned-15",
    "owned-16", "owned-17", "owned-18", "owned-19", "owned-20",
    "forked", "excluded"
};
static char repositories_json[8192];
static int include_forks;
static int graphql_color_queries;
static int graphql_repo_count;
static int graphql_saw_fork;
static int graphql_saw_prime_ext;

static char *duplicate(const char *text)
{
    size_t length = strlen(text) + 1;
    char *copy = malloc(length);
    assert(copy);
    memcpy(copy, text, length);
    return copy;
}

static void build_repository_fixture(void)
{
    size_t length = 0;
    length += (size_t)snprintf(repositories_json + length, sizeof(repositories_json) - length, "[");
    for (size_t i = 0; i < FIXTURE_REPO_COUNT; ++i) {
        int is_fork = strcmp(repo_names[i], "forked") == 0;
        length += (size_t)snprintf(
            repositories_json + length, sizeof(repositories_json) - length,
            "%s{\"full_name\":\"Bingzgoj/%s\",\"fork\":%s,\"stargazers_count\":0,\"forks_count\":0,\"languages_url\":\"https://api.example/languages/%s\"}",
            i ? "," : "", repo_names[i], is_fork ? "true" : "false", repo_names[i]);
        assert(length < sizeof(repositories_json));
    }
    snprintf(repositories_json + length, sizeof(repositories_json) - length, "]");
}

char *github_get(const char *url, const char *token)
{
    (void)token;
    if (strstr(url, "/users/Bingzgoj")) return duplicate("{\"name\":\"Bingzgoj\"}");
    if (strstr(url, "/user/repos?")) return duplicate(repositories_json);
    if (strstr(url, "/languages/")) return duplicate("{\"C++\":1}");
    if (strstr(url, "/commits?")) return duplicate("[]");
    if (strstr(url, "/traffic/views")) return duplicate("{\"views\":[]}");
    fprintf(stderr, "Unexpected REST request: %s\n", url);
    return NULL;
}

char *github_graphql(const char *token, const char *query)
{
    (void)token;
    if (!strstr(query, "repository(owner:")) {
        return duplicate("{\"data\":{\"user\":{\"contributionsCollection\":{\"contributionYears\":[]}}}}");
    }

    graphql_color_queries++;
    assert(strstr(query, "owner: \"Bingzgoj\""));
    if (strstr(query, "name: \"prime_ext\"")) graphql_saw_prime_ext = 1;
    int query_repo_count = 0;
    char response[8192] = "{\"data\":{";
    size_t response_length = strlen(response);
    for (int i = 0; i < REPOS_PER_QUERY; ++i) {
        char alias[64];
        snprintf(alias, sizeof(alias), "repo%d: repository(owner:", i);
        if (!strstr(query, alias)) continue;
        query_repo_count++;
        char field[160];
        snprintf(field, sizeof(field),
                 "%s\"repo%d\":{\"languages\":{\"edges\":[{\"node\":{\"name\":\"C++\",\"color\":\"#f34b7d\"}}]}}",
                 query_repo_count > 1 ? "," : "", i);
        response_length += (size_t)snprintf(response + response_length,
                                             sizeof(response) - response_length, "%s", field);
        graphql_repo_count++;
    }
    assert(query_repo_count > 0 && query_repo_count <= REPOS_PER_QUERY);
    assert(!strstr(query, "name: \"excluded\""));
    if (strstr(query, "name: \"forked\"")) graphql_saw_fork = 1;
    if (!include_forks) assert(!graphql_saw_fork);
    snprintf(response + response_length, sizeof(response) - response_length, "}}}");
    return duplicate(response);
}

void log_info(const char *fmt, ...)
{
    (void)fmt;
}

void log_warn(const char *fmt, ...)
{
    (void)fmt;
}

void log_error(const char *fmt, ...)
{
    (void)fmt;
}

static void check_language_color(int count_forks, int expected_bytes, int expected_repos)
{
    GitStats stats;
    graphql_color_queries = 0;
    graphql_repo_count = 0;
    graphql_saw_fork = 0;
    graphql_saw_prime_ext = 0;
    include_forks = count_forks;

    assert(build_stats("Bingzgoj", "test-token", count_forks, &stats) == 0);
    assert(stats.lang_count == 1);
    assert(strcmp(stats.langs[0].name, "C++") == 0);
    assert(strcmp(stats.langs[0].color, "#f34b7d") == 0);
    assert(stats.langs[0].bytes == expected_bytes);
    assert(graphql_color_queries == 2);
    assert(graphql_repo_count == expected_repos);
    assert(graphql_saw_fork == count_forks);
    assert(graphql_saw_prime_ext);
}

int main(void)
{
    build_repository_fixture();
    assert(setenv("EXCLUDED", "Bingzgoj/excluded", 1) == 0);
    check_language_color(0, 21, 21);
    check_language_color(1, 22, 22);
    puts("language color tests passed");
    return 0;
}
