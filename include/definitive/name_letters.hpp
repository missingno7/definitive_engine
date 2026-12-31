#pragma once

#include <string_view>

namespace def {
// Canonically decomposable Latin letters. Combining marks and letters with
// no plain ASCII base have no representation in the original game fonts.
inline char name_letter(char32_t value) {
    if (value >= 32 && value <= 126) return static_cast<char>(value);
    if (std::u32string_view(U"\u00e0\u00e1\u00e2\u00e3\u00e4\u00e5\u0101\u0103\u0105\u01ce\u01df\u01e1\u01fb\u0201\u0203\u0227\u1e01\u1ea1\u1ea3\u1ea5\u1ea7\u1ea9\u1eab\u1ead\u1eaf\u1eb1\u1eb3\u1eb5\u1eb7").find(value) != std::u32string_view::npos) return 'a';
    if (std::u32string_view(U"\u1e03\u1e05\u1e07").find(value) != std::u32string_view::npos) return 'b';
    if (std::u32string_view(U"\u00e7\u0107\u0109\u010b\u010d\u1e09").find(value) != std::u32string_view::npos) return 'c';
    if (std::u32string_view(U"\u010f\u1e0b\u1e0d\u1e0f\u1e11\u1e13").find(value) != std::u32string_view::npos) return 'd';
    if (std::u32string_view(U"\u00e8\u00e9\u00ea\u00eb\u0113\u0115\u0117\u0119\u011b\u0205\u0207\u0229\u1e15\u1e17\u1e19\u1e1b\u1e1d\u1eb9\u1ebb\u1ebd\u1ebf\u1ec1\u1ec3\u1ec5\u1ec7").find(value) != std::u32string_view::npos) return 'e';
    if (std::u32string_view(U"\u1e1f").find(value) != std::u32string_view::npos) return 'f';
    if (std::u32string_view(U"\u011d\u011f\u0121\u0123\u01e7\u01f5\u1e21").find(value) != std::u32string_view::npos) return 'g';
    if (std::u32string_view(U"\u0125\u021f\u1e23\u1e25\u1e27\u1e29\u1e2b\u1e96").find(value) != std::u32string_view::npos) return 'h';
    if (std::u32string_view(U"\u00ec\u00ed\u00ee\u00ef\u0129\u012b\u012d\u012f\u01d0\u0209\u020b\u1e2d\u1e2f\u1ec9\u1ecb").find(value) != std::u32string_view::npos) return 'i';
    if (std::u32string_view(U"\u0135\u01f0").find(value) != std::u32string_view::npos) return 'j';
    if (std::u32string_view(U"\u0137\u01e9\u1e31\u1e33\u1e35").find(value) != std::u32string_view::npos) return 'k';
    if (std::u32string_view(U"\u013a\u013c\u013e\u1e37\u1e39\u1e3b\u1e3d").find(value) != std::u32string_view::npos) return 'l';
    if (std::u32string_view(U"\u1e3f\u1e41\u1e43").find(value) != std::u32string_view::npos) return 'm';
    if (std::u32string_view(U"\u00f1\u0144\u0146\u0148\u01f9\u1e45\u1e47\u1e49\u1e4b").find(value) != std::u32string_view::npos) return 'n';
    if (std::u32string_view(U"\u00f2\u00f3\u00f4\u00f5\u00f6\u014d\u014f\u0151\u01a1\u01d2\u01eb\u01ed\u020d\u020f\u022b\u022d\u022f\u0231\u1e4d\u1e4f\u1e51\u1e53\u1ecd\u1ecf\u1ed1\u1ed3\u1ed5\u1ed7\u1ed9\u1edb\u1edd\u1edf\u1ee1\u1ee3").find(value) != std::u32string_view::npos) return 'o';
    if (std::u32string_view(U"\u1e55\u1e57").find(value) != std::u32string_view::npos) return 'p';
    if (std::u32string_view(U"\u0155\u0157\u0159\u0211\u0213\u1e59\u1e5b\u1e5d\u1e5f").find(value) != std::u32string_view::npos) return 'r';
    if (std::u32string_view(U"\u015b\u015d\u015f\u0161\u0219\u1e61\u1e63\u1e65\u1e67\u1e69").find(value) != std::u32string_view::npos) return 's';
    if (std::u32string_view(U"\u0163\u0165\u021b\u1e6b\u1e6d\u1e6f\u1e71\u1e97").find(value) != std::u32string_view::npos) return 't';
    if (std::u32string_view(U"\u00f9\u00fa\u00fb\u00fc\u0169\u016b\u016d\u016f\u0171\u0173\u01b0\u01d4\u01d6\u01d8\u01da\u01dc\u0215\u0217\u1e73\u1e75\u1e77\u1e79\u1e7b\u1ee5\u1ee7\u1ee9\u1eeb\u1eed\u1eef\u1ef1").find(value) != std::u32string_view::npos) return 'u';
    if (std::u32string_view(U"\u1e7d\u1e7f").find(value) != std::u32string_view::npos) return 'v';
    if (std::u32string_view(U"\u0175\u1e81\u1e83\u1e85\u1e87\u1e89\u1e98").find(value) != std::u32string_view::npos) return 'w';
    if (std::u32string_view(U"\u1e8b\u1e8d").find(value) != std::u32string_view::npos) return 'x';
    if (std::u32string_view(U"\u00fd\u00ff\u0177\u0233\u1e8f\u1e99\u1ef3\u1ef5\u1ef7\u1ef9").find(value) != std::u32string_view::npos) return 'y';
    if (std::u32string_view(U"\u017a\u017c\u017e\u1e91\u1e93\u1e95").find(value) != std::u32string_view::npos) return 'z';
    if (std::u32string_view(U"\u00c0\u00c1\u00c2\u00c3\u00c4\u00c5\u0100\u0102\u0104\u01cd\u01de\u01e0\u01fa\u0200\u0202\u0226\u1e00\u1ea0\u1ea2\u1ea4\u1ea6\u1ea8\u1eaa\u1eac\u1eae\u1eb0\u1eb2\u1eb4\u1eb6").find(value) != std::u32string_view::npos) return 'A';
    if (std::u32string_view(U"\u1e02\u1e04\u1e06").find(value) != std::u32string_view::npos) return 'B';
    if (std::u32string_view(U"\u00c7\u0106\u0108\u010a\u010c\u1e08").find(value) != std::u32string_view::npos) return 'C';
    if (std::u32string_view(U"\u010e\u1e0a\u1e0c\u1e0e\u1e10\u1e12").find(value) != std::u32string_view::npos) return 'D';
    if (std::u32string_view(U"\u00c8\u00c9\u00ca\u00cb\u0112\u0114\u0116\u0118\u011a\u0204\u0206\u0228\u1e14\u1e16\u1e18\u1e1a\u1e1c\u1eb8\u1eba\u1ebc\u1ebe\u1ec0\u1ec2\u1ec4\u1ec6").find(value) != std::u32string_view::npos) return 'E';
    if (std::u32string_view(U"\u1e1e").find(value) != std::u32string_view::npos) return 'F';
    if (std::u32string_view(U"\u011c\u011e\u0120\u0122\u01e6\u01f4\u1e20").find(value) != std::u32string_view::npos) return 'G';
    if (std::u32string_view(U"\u0124\u021e\u1e22\u1e24\u1e26\u1e28\u1e2a").find(value) != std::u32string_view::npos) return 'H';
    if (std::u32string_view(U"\u00cc\u00cd\u00ce\u00cf\u0128\u012a\u012c\u012e\u0130\u01cf\u0208\u020a\u1e2c\u1e2e\u1ec8\u1eca").find(value) != std::u32string_view::npos) return 'I';
    if (std::u32string_view(U"\u0134").find(value) != std::u32string_view::npos) return 'J';
    if (std::u32string_view(U"\u0136\u01e8\u1e30\u1e32\u1e34").find(value) != std::u32string_view::npos) return 'K';
    if (std::u32string_view(U"\u0139\u013b\u013d\u1e36\u1e38\u1e3a\u1e3c").find(value) != std::u32string_view::npos) return 'L';
    if (std::u32string_view(U"\u1e3e\u1e40\u1e42").find(value) != std::u32string_view::npos) return 'M';
    if (std::u32string_view(U"\u00d1\u0143\u0145\u0147\u01f8\u1e44\u1e46\u1e48\u1e4a").find(value) != std::u32string_view::npos) return 'N';
    if (std::u32string_view(U"\u00d2\u00d3\u00d4\u00d5\u00d6\u014c\u014e\u0150\u01a0\u01d1\u01ea\u01ec\u020c\u020e\u022a\u022c\u022e\u0230\u1e4c\u1e4e\u1e50\u1e52\u1ecc\u1ece\u1ed0\u1ed2\u1ed4\u1ed6\u1ed8\u1eda\u1edc\u1ede\u1ee0\u1ee2").find(value) != std::u32string_view::npos) return 'O';
    if (std::u32string_view(U"\u1e54\u1e56").find(value) != std::u32string_view::npos) return 'P';
    if (std::u32string_view(U"\u0154\u0156\u0158\u0210\u0212\u1e58\u1e5a\u1e5c\u1e5e").find(value) != std::u32string_view::npos) return 'R';
    if (std::u32string_view(U"\u015a\u015c\u015e\u0160\u0218\u1e60\u1e62\u1e64\u1e66\u1e68").find(value) != std::u32string_view::npos) return 'S';
    if (std::u32string_view(U"\u0162\u0164\u021a\u1e6a\u1e6c\u1e6e\u1e70").find(value) != std::u32string_view::npos) return 'T';
    if (std::u32string_view(U"\u00d9\u00da\u00db\u00dc\u0168\u016a\u016c\u016e\u0170\u0172\u01af\u01d3\u01d5\u01d7\u01d9\u01db\u0214\u0216\u1e72\u1e74\u1e76\u1e78\u1e7a\u1ee4\u1ee6\u1ee8\u1eea\u1eec\u1eee\u1ef0").find(value) != std::u32string_view::npos) return 'U';
    if (std::u32string_view(U"\u1e7c\u1e7e").find(value) != std::u32string_view::npos) return 'V';
    if (std::u32string_view(U"\u0174\u1e80\u1e82\u1e84\u1e86\u1e88").find(value) != std::u32string_view::npos) return 'W';
    if (std::u32string_view(U"\u1e8a\u1e8c").find(value) != std::u32string_view::npos) return 'X';
    if (std::u32string_view(U"\u00dd\u0176\u0178\u0232\u1e8e\u1ef2\u1ef4\u1ef6\u1ef8").find(value) != std::u32string_view::npos) return 'Y';
    if (std::u32string_view(U"\u0179\u017b\u017d\u1e90\u1e92\u1e94").find(value) != std::u32string_view::npos) return 'Z';
    return 0;
}
} // namespace def
