// Demo C/C++ program for Flex + Bison LALR(1) Parser
int factorial(int n) {
    int res = 1;
    int i = 2;
    while (i <= n) {
        res *= i;
        ++i;
    }
    return res;
}

int main() {
    int n = 5;
    int fact = factorial(n);
    double bonus = 2.5 * n + 1.5;
    int sum = 0;

    for (int k = 1; k <= 4; ++k) {
        if (k % 2 == 0) {
            sum += k * 10;
        } else {
            sum += k;
        }
    }

    printf("Factorial(5) =", fact);
    printf("Bonus =", bonus);
    printf("Loop sum =", sum);

    return 0;
}
