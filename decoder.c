#include <stdio.h>

unsigned int inst;

int main() {
	printf("Enter an instruction: ");
	scanf("%b", &inst);

	printf("%d\n", inst);
	return 0;
}
