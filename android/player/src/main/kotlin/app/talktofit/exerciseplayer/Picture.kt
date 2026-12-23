package app.talktofit.exerciseplayer

import android.graphics.BitmapFactory
import android.opengl.GLES30.*
import java.io.IOException
import java.nio.ByteBuffer

/** The picture of a skin. It is grey, so one byte per pixel is enough. */
internal class Picture(private val width: Int, private val height: Int, private val pixels: ByteBuffer) {
    fun upload(): Int {
        val id = table(width, height, GL_R8, GL_RED, GL_UNSIGNED_BYTE, pixels)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR)
        glGenerateMipmap(GL_TEXTURE_2D)
        return id
    }

    companion object {
        fun decode(jpeg: ByteArray): Picture {
            val bitmap = BitmapFactory.decodeByteArray(jpeg, 0, jpeg.size) ?: throw IOException("Damaged picture")
            val pixels = direct(bitmap.width * bitmap.height)
            val row = IntArray(bitmap.width)
            for (y in 0..<bitmap.height) {
                bitmap.getPixels(row, 0, row.size, 0, y, row.size, 1)
                for (pixel in row) pixels.put((pixel shr 8).toByte())
            }
            pixels.rewind()
            return Picture(bitmap.width, bitmap.height, pixels).also { bitmap.recycle() }
        }
    }
}
