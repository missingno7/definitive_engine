"""Compare ordered, named observations without interpreting a game's clock."""
from dataclasses import dataclass
from itertools import zip_longest


@dataclass(frozen=True)
class Difference:
    kind: str
    index: int
    key: str
    field: str
    expected: object
    actual: object


def first_difference(expected, actual):
    """Each input yields (key, ordered mapping). Missing evidence is incomplete."""
    for index, (left, right) in enumerate(zip_longest(expected, actual)):
        if left is None or right is None or left[0] != right[0]:
            return Difference("incomplete", index, (left or right)[0], "record",
                              left and left[0], right and right[0])
        key, fields = left
        other = right[1]
        if fields == other:
            continue
        for field in dict.fromkeys((*fields, *other)):
            if field not in fields or field not in other:
                return Difference("incomplete", index, key, field, fields.get(field), other.get(field))
            if fields[field] != other[field]:
                return Difference("different", index, key, field, fields[field], other[field])
    return None
