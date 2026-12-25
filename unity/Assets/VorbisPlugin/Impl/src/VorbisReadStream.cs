namespace OggVorbis
{
    /// <summary>
    /// Decodes an ogg vorbis file step by step, without loading all of its samples to memory.
    /// Not thread safe. Dispose it to close the file.
    /// </summary>
    public sealed class VorbisReadStream : System.IDisposable
    {
        private System.IntPtr _state;

        public int Channels { get; }
        public int Frequency { get; }

        public VorbisReadStream(string filePath)
        {
            if (string.IsNullOrWhiteSpace(filePath))
            {
                throw new System.ArgumentException("The file path is null or white space");
            }
            if (!System.IO.File.Exists(filePath))
            {
                throw new System.IO.FileNotFoundException("The ogg file does not exist", filePath);
            }
            int returnCode = NativeBridge.OpenReadFileStream(out _state, NativeBridge.ToNativePath(filePath), out short channels, out int frequency);
            NativeErrorException.ThrowExceptionIfNecessary(returnCode);
            Channels = channels;
            Frequency = frequency;
        }

        ~VorbisReadStream()
        {
            Close();
        }

        /// <summary>
        /// Fills the buffer with interleaved samples.
        /// </summary>
        /// <returns>Count of samples per channel that were read, 0 at the end of the file.</returns>
        public int Read(float[] buffer)
        {
            if (buffer == null)
            {
                throw new System.ArgumentNullException(nameof(buffer));
            }
            if (_state == System.IntPtr.Zero)
            {
                throw new System.ObjectDisposedException(nameof(VorbisReadStream));
            }
            int samplesPerChannel = buffer.Length / Channels;
            if (samplesPerChannel == 0)
            {
                throw new System.ArgumentException("The buffer should have space for at least one sample per channel", nameof(buffer));
            }
            int result = NativeBridge.ReadFromFileStream(_state, buffer, samplesPerChannel);
            // Without this the finalizer can close the stream while the native code reads from it
            System.GC.KeepAlive(this);
            if (result < 0)
            {
                NativeErrorException.ThrowExceptionIfNecessary(result);
            }
            return result;
        }

        public void Dispose()
        {
            Close();
            System.GC.SuppressFinalize(this);
        }

        private void Close()
        {
            if (_state == System.IntPtr.Zero)
            {
                return;
            }
            NativeBridge.CloseFileStream(_state);
            _state = System.IntPtr.Zero;
        }
    }
}
