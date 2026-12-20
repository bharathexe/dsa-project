#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

#define DB_FILENAME "phonebook"
#define NAME_LEN 128
#define LINE_BUF 512

typedef struct {
    unsigned long long phone;
    char name[NAME_LEN];
} Contact;

static bool is_space_char(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\n' ||
           ch == '\r' || ch == '\v' || ch == '\f';
}

static bool is_digit_char(char ch) {
    return ch >= '0' && ch <= '9';
}

static char to_lower_char(char ch) {
    if (ch >= 'A' && ch <= 'Z') {
        return (char)(ch + ('a' - 'A'));
    }
    return ch;
}

static void trim_newline(char *str) {
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
        str[--len] = '\0';
    }
}

static char *trim_whitespace(char *str) {
    while (*str && is_space_char(*str)) {
        str++;
    }
    size_t len = strlen(str);
    while (len > 0 && is_space_char(str[len - 1])) {
        str[--len] = '\0';
    }
    return str;
}

static bool read_line(const char *prompt, char *buf, size_t size) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)size, stdin)) {
        return false;
    }
    if (strchr(buf, '\n') == NULL && !feof(stdin)) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }
    trim_newline(buf);
    return true;
}

static bool parse_phone(const char *str, unsigned long long *out_phone) {
    const char *p = trim_whitespace((char *)str);
    if (*p == '\0') return false;

    for (const char *c = p; *c != '\0'; c++) {
        if (!is_digit_char(*c)) {
            return false;
        }
    }

    unsigned long long val = 0;
    for (const char *c = p; *c != '\0'; c++) {
        unsigned long long digit = (unsigned long long)(*c - '0');
        if (val > (ULLONG_MAX - digit) / 10ULL) {
            return false;
        }
        val = val * 10ULL + digit;
    }

    *out_phone = val;
    return true;
}

static bool parse_index(const char *str, size_t min_val, size_t max_val, size_t *out_idx) {
    const char *p = trim_whitespace((char *)str);
    if (*p == '\0') return false;

    for (const char *c = p; *c != '\0'; c++) {
        if (!is_digit_char(*c)) {
            return false;
        }
    }

    size_t val = 0;
    for (const char *c = p; *c != '\0'; c++) {
        size_t digit = (size_t)(*c - '0');
        if (val > (SIZE_MAX - digit) / 10) {
            return false;
        }
        val = val * 10 + digit;
    }

    if (val < min_val || val > max_val) {
        return false;
    }

    *out_idx = val;
    return true;
}

static bool prompt_phone(const char *prompt, unsigned long long *out_phone) {
    char buf[LINE_BUF];
    while (true) {
        if (!read_line(prompt, buf, sizeof(buf))) {
            return false;
        }
        if (parse_phone(buf, out_phone)) {
            return true;
        }
        printf("Invalid phone number. Enter digits only (positive integer within range).\n");
    }
}

static bool prompt_name(const char *prompt, char *out_name, size_t size) {
    char buf[LINE_BUF];
    while (true) {
        if (!read_line(prompt, buf, sizeof(buf))) {
            return false;
        }
        char *cleaned = trim_whitespace(buf);
        if (*cleaned == '\0') {
            printf("Name cannot be empty.\n");
            continue;
        }
        for (char *p = cleaned; *p != '\0'; p++) {
            if (*p == '\t') *p = ' ';
        }
        snprintf(out_name, size, "%s", cleaned);
        return true;
    }
}

static bool ensure_db_exists(const char *filename) {
    FILE *fp = fopen(filename, "ab");
    if (!fp) {
        perror("Error opening phonebook file");
        return false;
    }
    fclose(fp);
    return true;
}

static bool append_contact_to_file(const char *filename, const Contact *c) {
    FILE *fp = fopen(filename, "a");
    if (!fp) {
        perror("Error writing to phonebook file");
        return false;
    }
    fprintf(fp, "%llu\t%s\n", c->phone, c->name);
    fclose(fp);
    return true;
}

static bool load_all_contacts(const char *filename, Contact **out_list, size_t *out_count) {
    *out_list = NULL;
    *out_count = 0;

    if (!ensure_db_exists(filename)) {
        return false;
    }

    FILE *fp = fopen(filename, "r");
    if (!fp) {
        perror("Error reading phonebook file");
        return false;
    }

    size_t capacity = 0;
    size_t count = 0;
    Contact *list = NULL;
    char line[LINE_BUF];

    while (fgets(line, sizeof(line), fp) != NULL) {
        trim_newline(line);
        if (line[0] == '\0') continue;

        char *tab = strchr(line, '\t');
        if (!tab) continue;
        *tab = '\0';

        unsigned long long phone = 0;
        if (!parse_phone(line, &phone)) continue;

        char *name = trim_whitespace(tab + 1);
        if (*name == '\0') continue;

        if (count == capacity) {
            size_t new_cap = (capacity == 0) ? 16 : capacity * 2;
            Contact *resized = realloc(list, new_cap * sizeof(Contact));
            if (!resized) {
                perror("Memory allocation failed");
                free(list);
                fclose(fp);
                return false;
            }
            list = resized;
            capacity = new_cap;
        }

        list[count].phone = phone;
        snprintf(list[count].name, NAME_LEN, "%s", name);
        count++;
    }

    fclose(fp);
    *out_list = list;
    *out_count = count;
    return true;
}

static bool save_all_contacts(const char *filename, const Contact *list, size_t count) {
    char temp_name[LINE_BUF];
    snprintf(temp_name, sizeof(temp_name), "%s.tmp", filename);

    FILE *fp = fopen(temp_name, "w");
    if (!fp) {
        perror("Error creating temporary file");
        return false;
    }

    for (size_t i = 0; i < count; i++) {
        if (fprintf(fp, "%llu\t%s\n", list[i].phone, list[i].name) < 0) {
            perror("Error writing contact");
            fclose(fp);
            remove(temp_name);
            return false;
        }
    }

    if (fclose(fp) != 0) {
        perror("Error closing temporary file");
        remove(temp_name);
        return false;
    }

    remove(filename);
    if (rename(temp_name, filename) != 0) {
        perror("Error finalizing phonebook file");
        remove(temp_name);
        return false;
    }

    return true;
}

static bool contains_case_insensitive(const char *haystack, const char *needle) {
    if (!needle || *needle == '\0') return true;
    size_t n_len = strlen(needle);
    size_t h_len = strlen(haystack);
    if (n_len > h_len) return false;

    for (size_t i = 0; i <= h_len - n_len; i++) {
        size_t j = 0;
        while (j < n_len) {
            char a = to_lower_char(haystack[i + j]);
            char b = to_lower_char(needle[j]);
            if (a != b) break;
            j++;
        }
        if (j == n_len) return true;
    }
    return false;
}

static void display_contacts(const char *filename) {
    Contact *list = NULL;
    size_t count = 0;
    if (!load_all_contacts(filename, &list, &count)) return;

    if (count == 0) {
        printf("Phonebook is empty.\n");
        free(list);
        return;
    }

    printf("\n--- All Contacts (%zu) ---\n", count);
    for (size_t i = 0; i < count; i++) {
        printf("%zu. %s - %llu\n", i + 1, list[i].name, list[i].phone);
    }

    free(list);
}

static void add_contact(const char *filename) {
    Contact c;
    if (!prompt_name("Enter name: ", c.name, sizeof(c.name))) return;
    if (!prompt_phone("Enter phone number: ", &c.phone)) return;

    if (append_contact_to_file(filename, &c)) {
        printf("Contact added: %s (%llu)\n", c.name, c.phone);
    }
}

static size_t print_matches_by_name(const Contact *list, size_t count, const char *query, bool show_index) {
    size_t matches = 0;
    for (size_t i = 0; i < count; i++) {
        if (contains_case_insensitive(list[i].name, query)) {
            matches++;
            if (show_index) {
                printf("  [%zu] %s - %llu\n", i + 1, list[i].name, list[i].phone);
            } else {
                printf("  %s - %llu\n", list[i].name, list[i].phone);
            }
        }
    }
    return matches;
}

static void edit_contact(const char *filename) {
    Contact *list = NULL;
    size_t count = 0;
    if (!load_all_contacts(filename, &list, &count)) return;

    if (count == 0) {
        printf("Phonebook is empty.\n");
        free(list);
        return;
    }

    char query[NAME_LEN];
    if (!read_line("Enter name (or part of name) to edit: ", query, sizeof(query))) {
        free(list);
        return;
    }
    char *trimmed = trim_whitespace(query);

    size_t *matched_indices = malloc(count * sizeof(size_t));
    if (!matched_indices) {
        perror("Memory allocation failed");
        free(list);
        return;
    }

    size_t m_count = 0;
    for (size_t i = 0; i < count; i++) {
        if (contains_case_insensitive(list[i].name, trimmed)) {
            matched_indices[m_count++] = i;
            printf("  [%zu] %s - %llu\n", m_count, list[i].name, list[i].phone);
        }
    }

    if (m_count == 0) {
        printf("No matching contacts found.\n");
        free(matched_indices);
        free(list);
        return;
    }

    size_t choice = 1;
    if (m_count > 1) {
        char buf[LINE_BUF];
        while (true) {
            printf("Select contact number (1-%zu): ", m_count);
            fflush(stdout);
            if (!read_line(NULL, buf, sizeof(buf))) {
                free(matched_indices);
                free(list);
                return;
            }
            if (parse_index(buf, 1, m_count, &choice)) {
                break;
            }
            printf("Please enter a number between 1 and %zu.\n", m_count);
        }
    }

    size_t target_idx = matched_indices[choice - 1];
    char new_name[NAME_LEN];
    unsigned long long new_phone = 0;

    printf("Editing '%s' (%llu)\n", list[target_idx].name, list[target_idx].phone);
    if (!prompt_name("Enter new name: ", new_name, sizeof(new_name))) {
        free(matched_indices);
        free(list);
        return;
    }
    if (!prompt_phone("Enter new phone number: ", &new_phone)) {
        free(matched_indices);
        free(list);
        return;
    }

    snprintf(list[target_idx].name, NAME_LEN, "%s", new_name);
    list[target_idx].phone = new_phone;

    if (save_all_contacts(filename, list, count)) {
        printf("Contact updated successfully.\n");
    }

    free(matched_indices);
    free(list);
}

static void delete_contacts(const char *filename) {
    Contact *list = NULL;
    size_t count = 0;
    if (!load_all_contacts(filename, &list, &count)) return;

    if (count == 0) {
        printf("Phonebook is empty.\n");
        free(list);
        return;
    }

    char buf[LINE_BUF];
    if (!read_line("Delete by (n)ame or (p)hone number? ", buf, sizeof(buf))) {
        free(list);
        return;
    }

    char *trimmed_mode = trim_whitespace(buf);
    char mode = trimmed_mode[0] ? to_lower_char(trimmed_mode[0]) : '\0';

    bool *to_delete = calloc(count, sizeof(bool));
    if (!to_delete) {
        perror("Memory allocation failed");
        free(list);
        return;
    }

    size_t found = 0;
    if (mode == 'p') {
        unsigned long long target_phone = 0;
        if (!prompt_phone("Enter phone number to delete: ", &target_phone)) {
            free(to_delete);
            free(list);
            return;
        }
        for (size_t i = 0; i < count; i++) {
            if (list[i].phone == target_phone) {
                to_delete[i] = true;
                found++;
                printf("  Matched: %s - %llu\n", list[i].name, list[i].phone);
            }
        }
    } else if (mode == 'n') {
        char query[NAME_LEN];
        if (!read_line("Enter name (or part of name) to delete: ", query, sizeof(query))) {
            free(to_delete);
            free(list);
            return;
        }
        char *trimmed = trim_whitespace(query);
        for (size_t i = 0; i < count; i++) {
            if (contains_case_insensitive(list[i].name, trimmed)) {
                to_delete[i] = true;
                found++;
                printf("  Matched: %s - %llu\n", list[i].name, list[i].phone);
            }
        }
    } else {
        printf("Invalid option.\n");
        free(to_delete);
        free(list);
        return;
    }

    if (found == 0) {
        printf("No matching contacts found.\n");
        free(to_delete);
        free(list);
        return;
    }

    if (!read_line("Confirm deletion of matching contact(s)? (y/n): ", buf, sizeof(buf))) {
        free(to_delete);
        free(list);
        return;
    }

    char *confirm = trim_whitespace(buf);
    if (!confirm[0] || to_lower_char(confirm[0]) != 'y') {
        printf("Deletion cancelled.\n");
        free(to_delete);
        free(list);
        return;
    }

    size_t new_count = 0;
    for (size_t i = 0; i < count; i++) {
        if (!to_delete[i]) {
            list[new_count++] = list[i];
        }
    }

    if (save_all_contacts(filename, list, new_count)) {
        printf("Deleted %zu contact(s).\n", found);
    }

    free(to_delete);
    free(list);
}

static bool parse_import_line(char *line, Contact *out) {
    trim_newline(line);
    char *s = trim_whitespace(line);
    if (*s == '\0' || *s == '#') return false;

    char *sep = strchr(s, ',');
    if (!sep) {
        sep = strchr(s, '\t');
    }
    if (!sep) return false;

    *sep = '\0';
    char *left = trim_whitespace(s);
    char *right = trim_whitespace(sep + 1);

    unsigned long long phone = 0;
    const char *name_src = NULL;

    if (parse_phone(right, &phone)) {
        name_src = left;
    } else if (parse_phone(left, &phone)) {
        name_src = right;
    } else {
        return false;
    }

    if (!name_src || *name_src == '\0') return false;

    snprintf(out->name, NAME_LEN, "%s", name_src);
    for (char *p = out->name; *p != '\0'; p++) {
        if (*p == '\t') *p = ' ';
    }
    out->phone = phone;
    return true;
}

static void import_contacts(const char *filename) {
    char import_path[LINE_BUF];
    if (!read_line("Enter path to import file: ", import_path, sizeof(import_path))) {
        return;
    }
    char *path = trim_whitespace(import_path);
    if (*path == '\0') {
        printf("File path cannot be empty.\n");
        return;
    }

    FILE *src = fopen(path, "r");
    if (!src) {
        perror("Error opening import file");
        return;
    }

    if (!ensure_db_exists(filename)) {
        fclose(src);
        return;
    }

    FILE *dst = fopen(filename, "a");
    if (!dst) {
        perror("Error opening phonebook file");
        fclose(src);
        return;
    }

    char line[LINE_BUF];
    size_t imported = 0;
    size_t skipped = 0;

    while (fgets(line, sizeof(line), src) != NULL) {
        Contact c;
        if (parse_import_line(line, &c)) {
            fprintf(dst, "%llu\t%s\n", c.phone, c.name);
            imported++;
        } else {
            trim_newline(line);
            char *trimmed_line = trim_whitespace(line);
            if (*trimmed_line != '\0' && *trimmed_line != '#') {
                skipped++;
            }
        }
    }

    fclose(dst);
    fclose(src);

    printf("Import complete: %zu added, %zu malformed line(s) skipped.\n", imported, skipped);
}

static void search_contacts(const char *filename) {
    Contact *list = NULL;
    size_t count = 0;
    if (!load_all_contacts(filename, &list, &count)) return;

    if (count == 0) {
        printf("Phonebook is empty.\n");
        free(list);
        return;
    }

    char buf[LINE_BUF];
    if (!read_line("Search by (n)ame or (p)hone number? ", buf, sizeof(buf))) {
        free(list);
        return;
    }

    char *trimmed_mode = trim_whitespace(buf);
    char mode = trimmed_mode[0] ? to_lower_char(trimmed_mode[0]) : '\0';
    size_t matches = 0;

    if (mode == 'n') {
        char query[NAME_LEN];
        if (!read_line("Enter name or substring to search: ", query, sizeof(query))) {
            free(list);
            return;
        }
        matches = print_matches_by_name(list, count, trim_whitespace(query), false);
    } else if (mode == 'p') {
        char query[LINE_BUF];
        if (!read_line("Enter phone number (or digits to match): ", query, sizeof(query))) {
            free(list);
            return;
        }
        char *trimmed = trim_whitespace(query);
        unsigned long long exact_num = 0;
        bool is_exact = parse_phone(trimmed, &exact_num);

        for (size_t i = 0; i < count; i++) {
            char num_str[32];
            snprintf(num_str, sizeof(num_str), "%llu", list[i].phone);
            if ((is_exact && list[i].phone == exact_num) ||
                (!is_exact && *trimmed != '\0' && strstr(num_str, trimmed) != NULL)) {
                printf("  %s - %llu\n", list[i].name, list[i].phone);
                matches++;
            }
        }
    } else {
        printf("Invalid search mode.\n");
        free(list);
        return;
    }

    printf("Total matches: %zu\n", matches);
    free(list);
}

static void print_menu(void) {
    printf("\n=== Phonebook (file: %s) ===\n", DB_FILENAME);
    printf("1. Add Contact\n");
    printf("2. Edit Contact\n");
    printf("3. Delete Contacts\n");
    printf("4. Import Contacts from a File\n");
    printf("5. Search Contacts\n");
    printf("6. Display All Contacts\n");
    printf("7. Exit\n");
    printf("Choose an option: ");
    fflush(stdout);
}

int main(void) {
    if (!ensure_db_exists(DB_FILENAME)) {
        return EXIT_FAILURE;
    }

    char choice_buf[LINE_BUF];
    while (true) {
        print_menu();
        if (!read_line(NULL, choice_buf, sizeof(choice_buf))) {
            printf("\n");
            break;
        }

        char *trimmed = trim_whitespace(choice_buf);
        if (strcmp(trimmed, "1") == 0) {
            add_contact(DB_FILENAME);
        } else if (strcmp(trimmed, "2") == 0) {
            edit_contact(DB_FILENAME);
        } else if (strcmp(trimmed, "3") == 0) {
            delete_contacts(DB_FILENAME);
        } else if (strcmp(trimmed, "4") == 0) {
            import_contacts(DB_FILENAME);
        } else if (strcmp(trimmed, "5") == 0) {
            search_contacts(DB_FILENAME);
        } else if (strcmp(trimmed, "6") == 0) {
            display_contacts(DB_FILENAME);
        } else if (strcmp(trimmed, "7") == 0) {
            printf("Exiting phonebook.\n");
            break;
        } else {
            printf("Invalid choice. Enter 1 through 7.\n");
        }
    }

    return EXIT_SUCCESS;
}
