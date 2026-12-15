#pragma once
#include <cctype>
#include <string>
using namespace std;

enum SortKey { SORT_ID, SORT_NAME, SORT_TYPE };

// stable, an item only moves past the ones it must come before
template <typename Item, typename Before>
void insertionSort (Item items[], int n, Before before) {
    for (int i = 1; i < n; i++) {
        Item key = items[i];
        int j = i - 1;
        while (j >= 0 && before(key, items[j])) {
            items[j + 1] = items[j];
            j--;
        }
        items[j + 1] = key;
    }
}

// negative, zero or positive like strcmp, ignoring case
int Compare_No_Case (const string& a, const string& b) {
    size_t shared = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < shared; i++) {
        int difference = tolower((unsigned char)a[i]) - tolower((unsigned char)b[i]);
        if (difference != 0) return difference;
    }
    return (int)a.size() - (int)b.size();
}

// an empty needle matches everything
bool Contains_No_Case (const string& text, const string& needle) {
    if (needle.size() > text.size()) return false;
    for (size_t start = 0; start + needle.size() <= text.size(); start++) {
        size_t matched = 0;
        while (matched < needle.size() && tolower((unsigned char)text[start + matched]) == tolower((unsigned char)needle[matched])) matched++;
        if (matched == needle.size()) return true;
    }
    return false;
}
