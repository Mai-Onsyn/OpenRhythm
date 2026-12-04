package mai_onsyn.open_rhythm.core.midi

class FlattenedNoteList(
    private val data: IntArray
) : List<Note> {
    override val size: Int
        get() = data.size shr 2

    override fun isEmpty(): Boolean = data.isEmpty()

    override fun contains(element: Note): Boolean {
        for (i in data.indices step 4) {
            if (
                data[i] == element.pvc &&
                data[i + 1] == element.tick &&
                data[i + 2] == element.duration &&
                data[i + 3] == element.depth
            ) return true
        }
        return false
    }

    override fun iterator(): Iterator<Note> = listIterator()

    @Deprecated("Don't use this method, It causes O(n^2) time usage")
    override fun containsAll(elements: Collection<Note>): Boolean {
        for (element in elements) {
            if (!contains(element)) return false
        }
        return true
    }

    override fun get(index: Int): Note {
        if (index !in indices) {
            throw IndexOutOfBoundsException("Index: $index, size: $size")
        }

        val i = index shl 2
        return Note(
            data[i],
            data[i + 1],
            data[i + 2],
            data[i + 3]
        )
    }

    override fun indexOf(element: Note): Int {
        for (index in indices) {
            val i = index shl 2
            if (
                data[i] == element.pvc &&
                data[i + 1] == element.tick &&
                data[i + 2] == element.duration &&
                data[i + 3] == element.depth
            ) {
                return index
            }
        }
        return -1
    }

    override fun lastIndexOf(element: Note): Int {
        for (index in size - 1 downTo 0) {
            val i = index shl 2
            if (
                data[i] == element.pvc &&
                data[i + 1] == element.tick &&
                data[i + 2] == element.duration &&
                data[i + 3] == element.depth
            ) {
                return index
            }
        }
        return -1
    }

    override fun listIterator(): ListIterator<Note> = listIterator(0)

    override fun listIterator(index: Int): ListIterator<Note> {
        return object : ListIterator<Note> {
            var i = index shl 2

            override fun next(): Note {
                if (!hasNext()) throw NoSuchElementException()

                return Note(
                    data[i],
                    data[i + 1],
                    data[i + 2],
                    data[i + 3]
                ).also { i += 4 }
            }

            override fun previous(): Note {
                if (!hasPrevious()) throw NoSuchElementException()

                return Note(
                    data[i - 4],
                    data[i - 3],
                    data[i - 2],
                    data[i - 1]
                ).also { i -= 4 }
            }

            override fun hasNext(): Boolean = i < data.size
            override fun hasPrevious(): Boolean = i >= 4
            override fun nextIndex(): Int = i shr 2
            override fun previousIndex(): Int = (i shr 2) - 1
        }
    }

    override fun subList(
        fromIndex: Int,
        toIndex: Int
    ): List<Note> {
        if (fromIndex < 0 || toIndex > size || fromIndex > toIndex) {
            throw IndexOutOfBoundsException(
                "fromIndex: $fromIndex, toIndex: $toIndex, size: $size"
            )
        }

        return FlattenedNoteList(
            data.copyOfRange(fromIndex shl 2, toIndex shl 2)
        )
    }

    fun setPVC(index: Int, value: Int) {
        data[index shl 2] = value
    }

    fun setTick(index: Int, value: Int) {
        data[(index shl 2) + 1] = value
    }

    fun setDuration(index: Int, value: Int) {
        data[(index shl 2) + 2] = value
    }

    fun setDepth(index: Int, value: Int) {
        data[(index shl 2) + 3] = value
    }
}