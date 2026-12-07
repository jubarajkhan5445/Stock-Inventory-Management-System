#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <math.h>

#define USERS_FILE       "users.txt"
#define PRODUCTS_FILE    "products.txt"
#define SUPPLIERS_FILE   "suppliers.txt"
#define TXNS_FILE        "transactions.txt"
#define TMP_FILE         "data.tmp"

#define LINE             512
#define MAX_USERS        100
#define MAX_PRODUCTS     1000
#define MAX_SUPPLIERS    200
#define MAX_QTY          1000000000
#define MAX_PRICE        1000000000.0

typedef struct {
    char username[50];
    char password[50];
    char role[10];
} User;

typedef struct {
    int id;
    char name[100];
    char category[100];
    int qty;
    int low;
    double price;
    int supplierId;
} Product;

typedef struct {
    int id;
    char name[100];
    char phone[50];
    char address[150];
} Supplier;

typedef struct {
    int id;
    int productId;
    int qty;
    char type[10];
    char datetime[30];
    char note[150];
    char username[50];
} Transaction;


static User users[MAX_USERS];
static int userCount = 0;

static Product products[MAX_PRODUCTS];
static int productCount = 0;

static Supplier suppliers[MAX_SUPPLIERS];
static int supplierCount = 0;




static void trim(char *s) {
    s[strcspn(s, "\r\n")] = '\0';
}



static void input(const char *prompt, char *s, size_t size) {
    size_t len;
    int ch;

    printf("%s", prompt);

    if (size == 0) {
        puts("Internal input error.");
        exit(EXIT_FAILURE);
    }

    if (fgets(s, (int)size, stdin) == NULL) {
        puts("\nInput closed. Exiting.");
        exit(EXIT_SUCCESS);
    }

    len = strlen(s);

    if (len > 0 && s[len - 1] == '\n') {
        s[len - 1] = '\0';
    } else {
        
        while ((ch = getchar()) != '\n' && ch != EOF) {
            
        }
        if (len == size - 1) {
            puts("Input was too long; extra characters were discarded.");
        }
    }

  
    trim(s);
}


static int num(const char *prompt) {
    char s[100];
    char *end;
    long value;

    for (;;) {
        input(prompt, s, sizeof s);
        errno = 0;
        value = strtol(s, &end, 10);

        while (isspace((unsigned char)*end)) {
            end++;
        }

        if (s[0] != '\0' && end != s && *end == '\0' &&
            errno != ERANGE && value >= INT_MIN && value <= INT_MAX) {
            return (int)value;
        }

        puts("Invalid number. Please enter a whole number.");
    }
}

static double money(const char *prompt) {
    char s[100];
    char *end;
    double value;

    for (;;) {
        input(prompt, s, sizeof s);
        errno = 0;
        value = strtod(s, &end);

        while (isspace((unsigned char)*end)) {
            end++;
        }

        if (s[0] != '\0' && end != s && *end == '\0' &&
            errno != ERANGE && isfinite(value) &&
            value >= 0.0 && value <= MAX_PRICE) {
            return value;
        }

        printf("Enter a valid amount from 0 to %.0f.\n", MAX_PRICE);
    }
}

static int confirm(const char *prompt) {
    char answer[16];
    input(prompt, answer, sizeof answer);
    return tolower((unsigned char)answer[0]) == 'y';
}

static void pause1(void) {
    char s[8];
    printf("\nPress Enter to continue...");
    if (fgets(s, sizeof s, stdin) == NULL) {
        exit(EXIT_SUCCESS);
    }
    if (strchr(s, '\n') == NULL) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            
        }
    }
}

static void copyStr(char *dest, size_t size, const char *src);

static void stamp(char *s, size_t size) {
    time_t now = time(NULL);
    struct tm *local = localtime(&now);

    if (local == NULL || strftime(s, size, "%Y-%m-%d %H:%M:%S", local) == 0) {
        copyStr(s, size, "Unknown");
    }
}


static void copyStr(char *dest, size_t size, const char *src) {
    if (size == 0) return;
    snprintf(dest, size, "%s", src != NULL ? src : "");
}

static int hasPipe(const char *s) {
    return strchr(s, '|') != NULL;
}

static int validText(const char *s) {
    return s[0] != '\0' && !hasPipe(s);
}

static int ciContains(const char *text, const char *query) {
    if (*query == '\0') return 1;

    for (; *text; text++) {
        const char *a = text;
        const char *b = query;

        while (*a && *b &&
               tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
            a++;
            b++;
        }

        if (*b == '\0') return 1;
    }
    return 0;
}

static int isAllDigits(const char *s) {
    if (*s == '\0') return 0;
    for (; *s; s++) {
        if (!isdigit((unsigned char)*s)) return 0;
    }
    return 1;
}

static int split(char *line, char **fields, int maxFields) {
    int count = 0;
    char *p;

    if (maxFields <= 0) return 0;

    fields[count++] = line;

    for (p = line; *p != '\0' && count < maxFields; p++) {
        if (*p == '|') {
            *p = '\0';
            fields[count++] = p + 1;
        }
    }
    return count;
}

static int replaceFile(const char *filename) {
    if (remove(filename) != 0 && errno != ENOENT) {
        printf("Could not replace %s.\n", filename);
        remove(TMP_FILE);
        return 0;
    }

    if (rename(TMP_FILE, filename) != 0) {
        printf("Could not rename temporary file to %s.\n", filename);
        return 0;
    }
    return 1;
}

static int touchFile(const char *filename) {
    FILE *file = fopen(filename, "a");
    if (file == NULL) {
        printf("Cannot create/open %s.\n", filename);
        return 0;
    }
    fclose(file);
    return 1;
}

static void loadUsers(void) {
    FILE *file = fopen(USERS_FILE, "r");
    char line[LINE];
    char *field[3];

    userCount = 0;
    if (file == NULL) return;

    while (userCount < MAX_USERS && fgets(line, sizeof line, file) != NULL) {
        User temp;
        trim(line);

        if (split(line, field, 3) != 3) continue;
        if (!validText(field[0]) || !validText(field[1]) || !validText(field[2])) continue;

        copyStr(temp.username, sizeof temp.username, field[0]);
        copyStr(temp.password, sizeof temp.password, field[1]);
        copyStr(temp.role, sizeof temp.role, field[2]);

        if (strcmp(temp.role, "admin") != 0 && strcmp(temp.role, "staff") != 0) continue;
        users[userCount++] = temp;
    }
    fclose(file);
}

static int saveUsers(void) {
    FILE *file = fopen(TMP_FILE, "w");
    int i;

    if (file == NULL) {
        puts("File error: cannot create temporary file.");
        return 0;
    }

    for (i = 0; i < userCount; i++) {
        if (fprintf(file, "%s|%s|%s\n",
                    users[i].username, users[i].password, users[i].role) < 0) {
            fclose(file);
            remove(TMP_FILE);
            puts("Error writing users file.");
            return 0;
        }
    }

    if (fclose(file) != 0) {
        remove(TMP_FILE);
        puts("Error closing users file.");
        return 0;
    }
    return replaceFile(USERS_FILE);
}

static int findUser(const char *name) {
    int i;
    for (i = 0; i < userCount; i++) {
        if (strcmp(users[i].username, name) == 0) return i;
    }
    return -1;
}

static void loadProducts(void) {
    FILE *file = fopen(PRODUCTS_FILE, "r");
    char line[LINE];
    char *field[7];

    productCount = 0;
    if (file == NULL) return;

    while (productCount < MAX_PRODUCTS && fgets(line, sizeof line, file) != NULL) {
        Product temp;
        char *end;
        long id, qty, low, supplier;
        double price;

        trim(line);
        if (split(line, field, 7) != 7) continue;

        errno = 0;
        id = strtol(field[0], &end, 10);
        if (*field[0] == '\0' || *end != '\0' || errno == ERANGE || id <= 0 || id > INT_MAX) continue;

        errno = 0;
        qty = strtol(field[3], &end, 10);
        if (*field[3] == '\0' || *end != '\0' || errno == ERANGE || qty < 0 || qty > MAX_QTY) continue;

        errno = 0;
        low = strtol(field[4], &end, 10);
        if (*field[4] == '\0' || *end != '\0' || errno == ERANGE || low < 0 || low > MAX_QTY) continue;

        errno = 0;
        price = strtod(field[5], &end);
        if (*field[5] == '\0' || *end != '\0' || errno == ERANGE ||
            !isfinite(price) || price < 0.0 || price > MAX_PRICE) continue;

        errno = 0;
        supplier = strtol(field[6], &end, 10);
        if (*field[6] == '\0' || *end != '\0' || errno == ERANGE ||
            supplier < 0 || supplier > INT_MAX) continue;

        if (!validText(field[1]) || !validText(field[2])) continue;

        temp.id = (int)id;
        temp.qty = (int)qty;
        temp.low = (int)low;
        temp.price = price;
        temp.supplierId = (int)supplier;
        copyStr(temp.name, sizeof temp.name, field[1]);
        copyStr(temp.category, sizeof temp.category, field[2]);

        products[productCount++] = temp;
    }
    fclose(file);
}

static int saveProducts(void) {
    FILE *file = fopen(TMP_FILE, "w");
    int i;

    if (file == NULL) {
        puts("File error: cannot create temporary file.");
        return 0;
    }

    for (i = 0; i < productCount; i++) {
        Product *p = &products[i];
        if (fprintf(file, "%d|%s|%s|%d|%d|%.2f|%d\n",
                    p->id, p->name, p->category, p->qty,
                    p->low, p->price, p->supplierId) < 0) {
            fclose(file);
            remove(TMP_FILE);
            puts("Error writing products file.");
            return 0;
        }
    }

    if (fclose(file) != 0) {
        remove(TMP_FILE);
        puts("Error closing products file.");
        return 0;
    }
    return replaceFile(PRODUCTS_FILE);
}

static int findProduct(int id) {
    int i;
    for (i = 0; i < productCount; i++) {
        if (products[i].id == id) return i;
    }
    return -1;
}

static int nextProductId(void) {
    int i, maximum = 0;
    for (i = 0; i < productCount; i++) {
        if (products[i].id > maximum) maximum = products[i].id;
    }
    return maximum == INT_MAX ? -1 : maximum + 1;
}

static void loadSuppliers(void) {
    FILE *file = fopen(SUPPLIERS_FILE, "r");
    char line[LINE];
    char *field[4];

    supplierCount = 0;
    if (file == NULL) return;

    while (supplierCount < MAX_SUPPLIERS && fgets(line, sizeof line, file) != NULL) {
        Supplier temp;
        char *end;
        long id;

        trim(line);
        if (split(line, field, 4) != 4) continue;

        errno = 0;
        id = strtol(field[0], &end, 10);
        if (*field[0] == '\0' || *end != '\0' || errno == ERANGE || id <= 0 || id > INT_MAX) continue;
        if (!validText(field[1]) || hasPipe(field[2]) || hasPipe(field[3])) continue;

        temp.id = (int)id;
        copyStr(temp.name, sizeof temp.name, field[1]);
        copyStr(temp.phone, sizeof temp.phone, field[2]);
        copyStr(temp.address, sizeof temp.address, field[3]);
        suppliers[supplierCount++] = temp;
    }
    fclose(file);
}

static int saveSuppliers(void) {
    FILE *file = fopen(TMP_FILE, "w");
    int i;

    if (file == NULL) {
        puts("File error: cannot create temporary file.");
        return 0;
    }

    for (i = 0; i < supplierCount; i++) {
        Supplier *s = &suppliers[i];
        if (fprintf(file, "%d|%s|%s|%s\n",
                    s->id, s->name, s->phone, s->address) < 0) {
            fclose(file);
            remove(TMP_FILE);
            puts("Error writing suppliers file.");
            return 0;
        }
    }

    if (fclose(file) != 0) {
        remove(TMP_FILE);
        puts("Error closing suppliers file.");
        return 0;
    }
    return replaceFile(SUPPLIERS_FILE);
}

static int findSupplier(int id) {
    int i;
    for (i = 0; i < supplierCount; i++) {
        if (suppliers[i].id == id) return i;
    }
    return -1;
}

static int nextSupplierId(void) {
    int i, maximum = 0;
    for (i = 0; i < supplierCount; i++) {
        if (suppliers[i].id > maximum) maximum = suppliers[i].id;
    }
    return maximum == INT_MAX ? -1 : maximum + 1;
}

static int parseTxn(char *line, Transaction *t) {
    char *field[7];
    char *end;
    long id, pid, qty;

    trim(line);
    if (split(line, field, 7) != 7) return 0;

    errno = 0;
    id = strtol(field[0], &end, 10);
    if (*field[0] == '\0' || *end != '\0' || errno == ERANGE || id <= 0 || id > INT_MAX) return 0;

    errno = 0;
    pid = strtol(field[2], &end, 10);
    if (*field[2] == '\0' || *end != '\0' || errno == ERANGE || pid <= 0 || pid > INT_MAX) return 0;

    errno = 0;
    qty = strtol(field[3], &end, 10);
    if (*field[3] == '\0' || *end != '\0' || errno == ERANGE || qty <= 0 || qty > MAX_QTY) return 0;

    if (strcmp(field[1], "IN") != 0 && strcmp(field[1], "OUT") != 0) return 0;

    t->id = (int)id;
    t->productId = (int)pid;
    t->qty = (int)qty;
    copyStr(t->type, sizeof t->type, field[1]);
    copyStr(t->datetime, sizeof t->datetime, field[4]);
    copyStr(t->note, sizeof t->note, field[5]);
    copyStr(t->username, sizeof t->username, field[6]);
    return 1;
}

static int nextTxnId(void) {
    FILE *file = fopen(TXNS_FILE, "r");
    char line[LINE];
    Transaction t;
    int maximum = 0;

    if (file == NULL) return 1;

    while (fgets(line, sizeof line, file) != NULL) {
        if (parseTxn(line, &t) && t.id > maximum) maximum = t.id;
    }
    fclose(file);

    return maximum == INT_MAX ? -1 : maximum + 1;
}

static int recordTxn(const char *type, int productId, int quantity,
                     const char *note, const char *username) {
    Transaction t;
    FILE *file;
    int id = nextTxnId();

    if (id < 0) {
        puts("Transaction ID limit reached.");
        return 0;
    }

    t.id = id;
    t.productId = productId;
    t.qty = quantity;
    copyStr(t.type, sizeof t.type, type);
    stamp(t.datetime, sizeof t.datetime);
    copyStr(t.note, sizeof t.note, note[0] ? note : "-");
    copyStr(t.username, sizeof t.username, username);

    file = fopen(TXNS_FILE, "a");
    if (file == NULL) {
        puts("Warning: could not open transaction file.");
        return 0;
    }

    if (fprintf(file, "%d|%s|%d|%d|%s|%s|%s\n",
                t.id, t.type, t.productId, t.qty,
                t.datetime, t.note, t.username) < 0) {
        fclose(file);
        puts("Warning: transaction could not be written.");
        return 0;
    }

    if (fclose(file) != 0) {
        puts("Warning: transaction file could not be closed correctly.");
        return 0;
    }
    return 1;
}

static void init(void) {
    int i, adminExists = 0;

    if (!touchFile(USERS_FILE) || !touchFile(PRODUCTS_FILE) ||
        !touchFile(SUPPLIERS_FILE) || !touchFile(TXNS_FILE)) {
        puts("One or more data files could not be initialized.");
        exit(EXIT_FAILURE);
    }

    loadUsers();
    for (i = 0; i < userCount; i++) {
        if (strcmp(users[i].role, "admin") == 0) {
            adminExists = 1;
            break;
        }
    }

    if (!adminExists) {
        if (userCount >= MAX_USERS) {
            puts("Cannot create default admin: user limit reached.");
            return;
        }

        copyStr(users[userCount].username, sizeof users[userCount].username, "admin");
        copyStr(users[userCount].password, sizeof users[userCount].password, "admin123");
        copyStr(users[userCount].role, sizeof users[userCount].role, "admin");
        userCount++;

        if (saveUsers()) {
            puts("Default administrator created: admin / admin123");
            puts("Please change the default password after login.");
        }
    }
}

static int login(User *loggedInUser) {
    char username[50], password[50];
    int i;

    input("Username: ", username, sizeof username);
    input("Password: ", password, sizeof password);

    loadUsers();
    for (i = 0; i < userCount; i++) {
        if (strcmp(username, users[i].username) == 0 &&
            strcmp(password, users[i].password) == 0) {
            *loggedInUser = users[i];
            printf("Welcome %s! (%s)\n", loggedInUser->username, loggedInUser->role);
            return 1;
        }
    }

    puts("Invalid login.");
    return 0;
}

static void addStaff(void) {
    User newUser;

    input("New username: ", newUser.username, sizeof newUser.username);
    input("New password: ", newUser.password, sizeof newUser.password);

    if (!validText(newUser.username) || !validText(newUser.password)) {
        puts("Username/password cannot be blank or contain '|'.");
        return;
    }

    loadUsers();
    if (findUser(newUser.username) >= 0) {
        puts("Username already exists.");
        return;
    }
    if (userCount >= MAX_USERS) {
        puts("User limit reached.");
        return;
    }

    copyStr(newUser.role, sizeof newUser.role, "staff");
    users[userCount++] = newUser;

    if (saveUsers()) puts("Staff account created.");
}

static void viewUsers(void) {
    int i;
    loadUsers();

    printf("\n%-25s %-10s\n", "USERNAME", "ROLE");
    printf("------------------------------------\n");
    for (i = 0; i < userCount; i++) {
        printf("%-25s %-10s\n", users[i].username, users[i].role);
    }
    if (userCount == 0) puts("No user accounts found.");
}

static void deleteStaff(void) {
    char username[50];
    int i, j;

    loadUsers();
    input("Staff username to delete: ", username, sizeof username);
    i = findUser(username);

    if (i < 0) {
        puts("User not found.");
        return;
    }
    if (strcmp(users[i].role, "admin") == 0) {
        puts("Administrator accounts cannot be deleted.");
        return;
    }
    if (!confirm("Delete this staff account? (y/n): ")) {
        puts("Cancelled.");
        return;
    }

    for (j = i; j < userCount - 1; j++) users[j] = users[j + 1];
    userCount--;

    if (saveUsers()) puts("Staff account deleted.");
}

static void changePassword(User *loggedInUser) {
    char oldPassword[50], newPassword[50];
    int i;

    loadUsers();
    input("Current password: ", oldPassword, sizeof oldPassword);
    i = findUser(loggedInUser->username);

    if (i < 0 || strcmp(users[i].password, oldPassword) != 0) {
        puts("Current password is incorrect.");
        return;
    }

    input("New password: ", newPassword, sizeof newPassword);
    if (!validText(newPassword)) {
        puts("Password cannot be blank or contain '|'.");
        return;
    }

    copyStr(users[i].password, sizeof users[i].password, newPassword);

    if (saveUsers()) {
        copyStr(loggedInUser->password, sizeof loggedInUser->password, newPassword);
        puts("Password changed successfully.");
    }
}

static void addSupplier(void) {
    Supplier s;
    int newId;

    loadSuppliers();
    if (supplierCount >= MAX_SUPPLIERS) {
        puts("Supplier limit reached.");
        return;
    }

    newId = nextSupplierId();
    if (newId < 0) {
        puts("Supplier ID limit reached.");
        return;
    }

    s.id = newId;
    input("Supplier name: ", s.name, sizeof s.name);
    input("Phone: ", s.phone, sizeof s.phone);
    input("Address: ", s.address, sizeof s.address);

    if (!validText(s.name) || hasPipe(s.phone) || hasPipe(s.address)) {
        puts("Invalid supplier fields. Name is required; '|' is not allowed.");
        return;
    }

    suppliers[supplierCount++] = s;
    if (saveSuppliers()) printf("Supplier added. ID = %d\n", s.id);
}

static void viewSuppliers(void) {
    int i;
    loadSuppliers();

    printf("\n%-5s %-24s %-18s %-30s\n", "ID", "NAME", "PHONE", "ADDRESS");
    for (i = 0; i < supplierCount; i++) {
        printf("%-5d %-24s %-18s %-30s\n",
               suppliers[i].id, suppliers[i].name,
               suppliers[i].phone, suppliers[i].address);
    }
    if (supplierCount == 0) puts("No suppliers recorded.");
}

static void updateSupplier(void) {
    int id, index, choice;
    char buffer[150];

    loadSuppliers();
    id = num("Supplier ID: ");
    index = findSupplier(id);

    if (index < 0) {
        puts("Supplier not found.");
        return;
    }

    puts("1. Name\n2. Phone\n3. Address");
    choice = num("Select field: ");

    switch (choice) {
        case 1:
            input("New name: ", buffer, sizeof buffer);
            if (!validText(buffer)) {
                puts("Invalid name.");
                return;
            }
            copyStr(suppliers[index].name, sizeof suppliers[index].name, buffer);
            break;

        case 2:
            input("New phone: ", buffer, sizeof buffer);
            if (hasPipe(buffer)) {
                puts("Invalid phone.");
                return;
            }
            copyStr(suppliers[index].phone, sizeof suppliers[index].phone, buffer);
            break;

        case 3:
            input("New address: ", buffer, sizeof buffer);
            if (hasPipe(buffer)) {
                puts("Invalid address.");
                return;
            }
            copyStr(suppliers[index].address, sizeof suppliers[index].address, buffer);
            break;

        default:
            puts("Invalid selection.");
            return;
    }

    if (saveSuppliers()) puts("Supplier updated.");
}

static void deleteSupplier(void) {
    int id, index, i, unlinked = 0;

    loadSuppliers();
    loadProducts();

    id = num("Supplier ID to delete: ");
    index = findSupplier(id);

    if (index < 0) {
        puts("Supplier not found.");
        return;
    }
    if (!confirm("Delete this supplier? (y/n): ")) {
        puts("Cancelled.");
        return;
    }

    for (i = 0; i < productCount; i++) {
        if (products[i].supplierId == id) {
            products[i].supplierId = 0;
            unlinked++;
        }
    }

    if (unlinked > 0 && !saveProducts()) {
        puts("Supplier was not deleted because product updates failed.");
        return;
    }

    for (i = index; i < supplierCount - 1; i++) suppliers[i] = suppliers[i + 1];
    supplierCount--;

    if (saveSuppliers()) {
        printf("Supplier deleted. %d product(s) were unlinked.\n", unlinked);
    }
}

static void pheader(void) {
    printf("\n%-5s %-22s %-15s %-8s %-8s %-10s %-8s\n",
           "ID", "NAME", "CATEGORY", "QTY", "REORDER", "PRICE", "SUPPLIER");
}

static void pshow(const Product *p) {
    printf("%-5d %-22.22s %-15.15s %-8d %-8d %-10.2f %-8d\n",
           p->id, p->name, p->category, p->qty, p->low, p->price, p->supplierId);
}

static void addProduct(void) {
    Product p;
    int newId;

    loadProducts();
    loadSuppliers();

    if (productCount >= MAX_PRODUCTS) {
        puts("Product limit reached.");
        return;
    }

    newId = nextProductId();
    if (newId < 0) {
        puts("Product ID limit reached.");
        return;
    }

    p.id = newId;
    input("Product name: ", p.name, sizeof p.name);
    input("Category: ", p.category, sizeof p.category);
    p.qty = num("Initial quantity: ");
    p.low = num("Reorder level: ");
    p.price = money("Unit price: ");
    p.supplierId = num("Supplier ID (0 if none): ");

    if (!validText(p.name) || !validText(p.category) ||
        p.qty < 0 || p.qty > MAX_QTY ||
        p.low < 0 || p.low > MAX_QTY ||
        p.supplierId < 0) {
        puts("Invalid product details.");
        return;
    }

    if (p.supplierId != 0 && findSupplier(p.supplierId) < 0) {
        puts("Supplier ID not found.");
        return;
    }

    products[productCount++] = p;
    if (!saveProducts()) {
        productCount--;
        return;
    }

    printf("Product added. ID = %d\n", p.id);
    if (p.qty > 0 && !recordTxn("IN", p.id, p.qty, "Initial stock", "system")) {
        puts("Warning: product was saved, but its initial transaction was not logged.");
    }
}

static void viewProducts(void) {
    int i;
    loadProducts();
    pheader();

    for (i = 0; i < productCount; i++) pshow(&products[i]);
    if (productCount == 0) puts("No products recorded.");
}

static void searchProduct(void) {
    char query[100];
    int i, found = 0;

    loadProducts();
    input("Search by product ID, name or category: ", query, sizeof query);

    if (query[0] == '\0') {
        puts("Nothing entered.");
        return;
    }

    pheader();
    for (i = 0; i < productCount; i++) {
        Product *p = &products[i];

        if ((isAllDigits(query) && p->id == atoi(query)) ||
            ciContains(p->name, query) || ciContains(p->category, query)) {
            pshow(p);
            found = 1;
        }
    }

    if (!found) puts("No matching product found.");
}

static void updateProduct(void) {
    int id, index, choice;

    loadProducts();
    loadSuppliers();

    id = num("Product ID: ");
    index = findProduct(id);

    if (index < 0) {
        puts("Product ID not found.");
        return;
    }

    puts("1. Name\n2. Category\n3. Quantity\n4. Reorder level\n5. Price\n6. Supplier");
    choice = num("Select field: ");

    switch (choice) {
        case 1: {
            char buffer[100];
            input("New name: ", buffer, sizeof buffer);
            if (!validText(buffer)) {
                puts("Invalid name.");
                return;
            }
            copyStr(products[index].name, sizeof products[index].name, buffer);
            break;
        }

        case 2: {
            char buffer[100];
            input("New category: ", buffer, sizeof buffer);
            if (!validText(buffer)) {
                puts("Invalid category.");
                return;
            }
            copyStr(products[index].category, sizeof products[index].category, buffer);
            break;
        }

        case 3: {
            int oldQty = products[index].qty;
            int newQty = num("New quantity: ");

            if (newQty < 0 || newQty > MAX_QTY) {
                puts("Quantity is outside the allowed range.");
                return;
            }

            products[index].qty = newQty;

            if (!saveProducts()) {
                products[index].qty = oldQty;
                return;
            }

            if (newQty > oldQty) {
                if (!recordTxn("IN", id, newQty - oldQty, "Manual adjustment", "admin"))
                    puts("Warning: quantity saved, but transaction logging failed.");
            } else if (newQty < oldQty) {
                if (!recordTxn("OUT", id, oldQty - newQty, "Manual adjustment", "admin"))
                    puts("Warning: quantity saved, but transaction logging failed.");
            }

            puts("Quantity updated.");
            return;
        }

        case 4: {
            int level = num("New reorder level: ");
            if (level < 0 || level > MAX_QTY) {
                puts("Reorder level is outside the allowed range.");
                return;
            }
            products[index].low = level;
            break;
        }

        case 5:
            products[index].price = money("New price: ");
            break;

        case 6: {
            int supplierId = num("Supplier ID (0 for none): ");
            if (supplierId < 0 ||
                (supplierId != 0 && findSupplier(supplierId) < 0)) {
                puts("Invalid supplier ID; no change made.");
                return;
            }
            products[index].supplierId = supplierId;
            break;
        }

        default:
            puts("Invalid selection.");
            return;
    }

    if (saveProducts()) puts("Product updated.");
}

static void deleteProduct(void) {
    int id, index, i;

    loadProducts();
    id = num("Product ID to delete: ");
    index = findProduct(id);

    if (index < 0) {
        puts("Product ID not found.");
        return;
    }

    printf("Product: %s (quantity: %d)\n", products[index].name, products[index].qty);
    if (!confirm("Delete this product? (y/n): ")) {
        puts("Cancelled.");
        return;
    }

    {
        Product deleted = products[index];

        for (i = index; i < productCount - 1; i++) products[i] = products[i + 1];
        productCount--;

        if (!saveProducts()) {
            for (i = productCount; i > index; i--) products[i] = products[i - 1];
            products[index] = deleted;
            productCount++;
            return;
        }
    }

    puts("Product deleted. Previous transaction history is retained.");
}

static void stockChange(const User *loggedInUser, const char *type) {
    int id, quantity, index, oldQty, newQty;
    char note[150];

    loadProducts();
    id = num("Product ID: ");
    index = findProduct(id);

    if (index < 0) {
        puts("Product not found.");
        return;
    }

    printf("%s - current quantity: %d\n", products[index].name, products[index].qty);
    quantity = num("Quantity: ");
    input("Reason/note: ", note, sizeof note);

    if (quantity <= 0 || quantity > MAX_QTY || hasPipe(note)) {
        puts("Invalid quantity or note. Quantity must be positive; '|' is not allowed.");
        return;
    }

    oldQty = products[index].qty;

    if (strcmp(type, "IN") == 0) {
        if (oldQty > MAX_QTY - quantity) {
            puts("Stock quantity limit would be exceeded.");
            return;
        }
        newQty = oldQty + quantity;
    } else if (strcmp(type, "OUT") == 0) {
        if (oldQty < quantity) {
            puts("Insufficient stock.");
            return;
        }
        newQty = oldQty - quantity;
    } else {
        puts("Invalid stock movement type.");
        return;
    }

    products[index].qty = newQty;
    if (!saveProducts()) {
        products[index].qty = oldQty;
        return;
    }

    if (!recordTxn(type, id, quantity, note, loggedInUser->username)) {
        puts("WARNING: stock was updated, but the transaction could not be logged.");
    }

    printf("Stock transaction completed. New quantity: %d\n", newQty);
    if (newQty <= products[index].low) {
        puts("*** ALERT: this product is at or below its reorder level! ***");
    }
}


static void transactions(void) {
    FILE *file;
    char line[LINE];
    Transaction t;
    int productId, shown = 0;

    productId = num("Product ID to filter (0 = all): ");
    if (productId < 0) {
        puts("Product ID cannot be negative.");
        return;
    }

    file = fopen(TXNS_FILE, "r");
    if (file == NULL) {
        puts("Transaction file could not be opened.");
        return;
    }

    printf("\n%-5s %-5s %-6s %-6s %-20s %-22s %-12s\n",
           "ID", "TYPE", "PROD", "QTY", "DATE", "NOTE", "USER");

    while (fgets(line, sizeof line, file) != NULL) {
        if (parseTxn(line, &t) && (productId == 0 || t.productId == productId)) {
            printf("%-5d %-5s %-6d %-6d %-20.20s %-22.22s %-12.12s\n",
                   t.id, t.type, t.productId, t.qty,
                   t.datetime, t.note, t.username);
            shown++;
        }
    }

    fclose(file);
    if (shown == 0) puts("No transactions found.");
}


static void lowReport(void) {
    int i, found = 0;

    loadProducts();
    puts("LOW STOCK PRODUCTS (quantity <= reorder level)");
    pheader();

    for (i = 0; i < productCount; i++) {
        if (products[i].qty <= products[i].low) {
            pshow(&products[i]);
            found = 1;
        }
    }

    if (!found) puts("No low-stock products.");
}

static void summary(void) {
    int i, low = 0;
    long long totalUnits = 0;
    double totalValue = 0.0;

    loadProducts();
    for (i = 0; i < productCount; i++) {
        totalUnits += products[i].qty;
        totalValue += (double)products[i].qty * products[i].price;
        if (products[i].qty <= products[i].low) low++;
    }

    printf("\nProduct types      : %d\n", productCount);
    printf("Total units        : %lld\n", totalUnits);
    printf("Low-stock products : %d\n", low);
    printf("Stock value        : %.2f\n", totalValue);
}

static void stockValue(void) {
    int i;
    double total = 0.0;

    loadProducts();
    printf("\n%-5s %-22s %-8s %-10s %-12s\n",
           "ID", "PRODUCT", "QTY", "PRICE", "VALUE");

    for (i = 0; i < productCount; i++) {
        double value = (double)products[i].qty * products[i].price;
        total += value;

        printf("%-5d %-22.22s %-8d %-10.2f %-12.2f\n",
               products[i].id, products[i].name,
               products[i].qty, products[i].price, value);
    }

    printf("%-47s %-12.2f\n", "TOTAL", total);
}

static void movementReport(void) {
    static long long stockIn[MAX_PRODUCTS];
    static long long stockOut[MAX_PRODUCTS];
    FILE *file;
    char line[LINE];
    Transaction t;
    int i;

    loadProducts();
    memset(stockIn, 0, sizeof stockIn);
    memset(stockOut, 0, sizeof stockOut);

    file = fopen(TXNS_FILE, "r");
    if (file != NULL) {
        while (fgets(line, sizeof line, file) != NULL) {
            if (parseTxn(line, &t)) {
                i = findProduct(t.productId);
                if (i >= 0) {
                    if (strcmp(t.type, "IN") == 0) stockIn[i] += t.qty;
                    else if (strcmp(t.type, "OUT") == 0) stockOut[i] += t.qty;
                }
            }
        }
        fclose(file);
    }

    printf("\n%-5s %-22s %-12s %-12s %-10s\n",
           "ID", "PRODUCT", "TOTAL IN", "TOTAL OUT", "CURRENT");

    for (i = 0; i < productCount; i++) {
        printf("%-5d %-22.22s %-12lld %-12lld %-10d\n",
               products[i].id, products[i].name,
               stockIn[i], stockOut[i], products[i].qty);
    }
}

static void lowStockNotice(void) {
    int i, count = 0;

    loadProducts();
    for (i = 0; i < productCount; i++) {
        if (products[i].qty <= products[i].low) count++;
    }

    if (count > 0) {
        printf("NOTICE: %d product(s) are at or below their reorder level.\n", count);
    }
}

static void staffMenu(User *loggedInUser) {
    int choice;

    lowStockNotice();

    do {
        puts("\n========== STAFF MENU ==========");
        puts("1. View products");
        puts("2. Search product");
        puts("3. Stock in");
        puts("4. Stock out");
        puts("5. View suppliers");
        puts("6. Low-stock report");
        puts("7. Transaction history");
        puts("8. Inventory summary");
        puts("9. Movement report");
        puts("10. Change password");
        puts("11. Logout");

        choice = num("Choice: ");

        switch (choice) {
            case 1: viewProducts(); break;
            case 2: searchProduct(); break;
            case 3: stockChange(loggedInUser, "IN"); break;
            case 4: stockChange(loggedInUser, "OUT"); break;
            case 5: viewSuppliers(); break;
            case 6: lowReport(); break;
            case 7: transactions(); break;
            case 8: summary(); break;
            case 9: movementReport(); break;
            case 10: changePassword(loggedInUser); break;
            case 11: puts("Logged out."); break;
            default: puts("Invalid choice.");
        }

        if (choice != 11) pause1();
    } while (choice != 11);
}

static void adminMenu(User *loggedInUser) {
    int choice;

    lowStockNotice();

    do {
        puts("\n============== ADMIN MENU ==============");
        puts(" 1. Add product          2. View products");
        puts(" 3. Search product       4. Update product");
        puts(" 5. Delete product       6. Stock in");
        puts(" 7. Stock out            8. Add supplier");
        puts(" 9. View suppliers      10. Update supplier");
        puts("11. Delete supplier     12. Low-stock report");
        puts("13. Transaction history 14. Inventory summary");
        puts("15. Stock value report  16. Movement report");
        puts("17. View accounts       18. Add staff account");
        puts("19. Delete staff        20. Change password");
        puts("21. Logout");

        choice = num("Choice: ");

        switch (choice) {
            case 1: addProduct(); break;
            case 2: viewProducts(); break;
            case 3: searchProduct(); break;
            case 4: updateProduct(); break;
            case 5: deleteProduct(); break;
            case 6: stockChange(loggedInUser, "IN"); break;
            case 7: stockChange(loggedInUser, "OUT"); break;
            case 8: addSupplier(); break;
            case 9: viewSuppliers(); break;
            case 10: updateSupplier(); break;
            case 11: deleteSupplier(); break;
            case 12: lowReport(); break;
            case 13: transactions(); break;
            case 14: summary(); break;
            case 15: stockValue(); break;
            case 16: movementReport(); break;
            case 17: viewUsers(); break;
            case 18: addStaff(); break;
            case 19: deleteStaff(); break;
            case 20: changePassword(loggedInUser); break;
            case 21: puts("Logged out."); break;
            default: puts("Invalid choice.");
        }

        if (choice != 21) pause1();
    } while (choice != 21);
}

int main(void) {
    int choice;
    User loggedInUser;

    init();

    puts("\n==============================================");
    puts("       STOCK & INVENTORY MANAGEMENT SYSTEM");
    puts("                 SE 133 - Group 06");
    puts("==============================================");

    do {
        puts("\n1. Login");
        puts("2. Exit");

        choice = num("Choice: ");

        switch (choice) {
            case 1:
                if (login(&loggedInUser)) {
                    if (strcmp(loggedInUser.role, "admin") == 0) {
                        adminMenu(&loggedInUser);
                    } else {
                        staffMenu(&loggedInUser);
                    }
                }
                break;

            case 2:
                puts("Thank you for using the system.");
                break;

            default:
                puts("Invalid choice.");
        }
    } while (choice != 2);

    return 0;
}