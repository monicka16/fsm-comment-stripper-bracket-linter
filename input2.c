#include <stdio.h>
// line comment with a bracket (
int main() {
    int a = 10 / 2; /* block
    comment with { bracket */
    printf("Hello // not a comment /* nor this */ (\n");
    char c = '(';
    char q = '\'';
    int b = a/**/+1;
    printf("multi \
line string");
    if (a > 1) {
        printf("%d", a);
    }
    int arr[3] = {1,2,3};
}

