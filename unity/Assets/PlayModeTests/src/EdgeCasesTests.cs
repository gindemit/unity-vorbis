using System.Collections.Generic;
using System.IO;
using NUnit.Framework;
using OggVorbis;
using UnityEngine;
using UnityEngine.TestTools;

namespace PlayModeTests
{
    public class EdgeCasesTests
    {
        private string _pathToFile;

        [SetUp]
        public void SetUp()
        {
            string filesFolder = Path.Combine(Application.persistentDataPath, Consts.TEST_FILE_DIR_NAME);
            Directory.CreateDirectory(filesFolder);
            _pathToFile = Path.Combine(filesFolder, "edge_case.ogg");
        }

        [TearDown]
        public void TearDown()
        {
            File.Delete(_pathToFile);
        }

        [Test]
        public void ShortClipsKeepTheirLength(
            [Values(1, 100, 1023, 1024, 1025, 1408, 5000)] int samples,
            [Values(1, 2)] int channels)
        {
            AudioClip source = CreateSineClip(samples, channels);

            VorbisPlugin.Save(_pathToFile, source, 0.9f);
            AssertClipsAreEqual(source, VorbisPlugin.Load(_pathToFile));

            byte[] bytes = VorbisPlugin.GetOggVorbis(source, 0.9f);
            AssertClipsAreEqual(source, VorbisPlugin.ToAudioClip(bytes, "Decoded"));
        }

        [Test]
        public void NotOggDataThrows()
        {
            byte[] garbage = new byte[5000];
            for (int i = 0; i < garbage.Length; ++i)
            {
                garbage[i] = (byte)(i * 31 + 7);
            }
            AssertThrowsNotOggStream(garbage);
        }

        [Test]
        public void FileCutInsideOfHeadersThrows()
        {
            byte[] bytes = VorbisPlugin.GetOggVorbis(CreateSineClip(5000, 2));
            System.Array.Resize(ref bytes, 200);
            AssertThrowsNotOggStream(bytes);
        }

        [Test]
        public void SaveWithInvalidQualityThrowsAndKeepsTheFile()
        {
            byte[] content = { 1, 2, 3 };
            File.WriteAllBytes(_pathToFile, content);
            AudioClip source = CreateSineClip(100, 1);

            var exception = Assert.Throws<NativeErrorException>(() => VorbisPlugin.Save(_pathToFile, source, 2f));
            Assert.AreEqual(NativeErrorCode.ERROR_INVALID_BASE_QUALITY_PARAMETER, exception.NativeErrorCode);
            Assert.AreEqual(content, File.ReadAllBytes(_pathToFile));

            exception = Assert.Throws<NativeErrorException>(() => VorbisPlugin.GetOggVorbis(source, 2f));
            Assert.AreEqual(NativeErrorCode.ERROR_INVALID_BASE_QUALITY_PARAMETER, exception.NativeErrorCode);
        }

        [Test]
        public void ClipWithUnreadableSamplesThrows()
        {
            AudioClip source = AudioClip.Create("Streamed", 1000, 1, 44100, true);
            LogAssert.ignoreFailingMessages = true;
            try
            {
                Assert.Throws<System.InvalidOperationException>(() => VorbisPlugin.Save(_pathToFile, source));
                Assert.IsFalse(File.Exists(_pathToFile));
                Assert.Throws<System.InvalidOperationException>(() => VorbisPlugin.GetOggVorbis(source));
            }
            finally
            {
                LogAssert.ignoreFailingMessages = false;
            }
        }

        [Test]
        public void ReadStreamReturnsAllSamples([Values(1, 2)] int channels)
        {
            AudioClip source = CreateSineClip(10000, channels);
            VorbisPlugin.Save(_pathToFile, source, 0.9f);

            var result = new List<float>();
            using (var stream = new VorbisReadStream(_pathToFile))
            {
                Assert.AreEqual(channels, stream.Channels);
                Assert.AreEqual(44100, stream.Frequency);
                float[] buffer = new float[1500 * channels];
                int read;
                while ((read = stream.Read(buffer)) > 0)
                {
                    for (int i = 0; i < read * channels; ++i)
                    {
                        result.Add(buffer[i]);
                    }
                }
            }
            AssertSamplesAreEqual(GetSamples(source), result.ToArray());
        }

        [Test]
        public void DisposedReadStreamThrowsAndReleasesTheFile()
        {
            VorbisPlugin.Save(_pathToFile, CreateSineClip(5000, 1));
            var stream = new VorbisReadStream(_pathToFile);
            stream.Dispose();
            stream.Dispose();
            Assert.Throws<System.ObjectDisposedException>(() => stream.Read(new float[10]));
            File.Delete(_pathToFile);
            Assert.IsFalse(File.Exists(_pathToFile));
        }

        [Test]
        public void NonEnglishFileNamesWork(
            [Values("\u0442\u0435\u0441\u0442.ogg", "\u97f3\u697d.ogg", "\u00fcml\u00e4ut.ogg")] string fileName)
        {
            _pathToFile = Path.Combine(Path.GetDirectoryName(_pathToFile), fileName);
            AudioClip source = CreateSineClip(5000, 2);

            VorbisPlugin.Save(_pathToFile, source, 0.9f);
            Assert.IsTrue(File.Exists(_pathToFile));
            AssertClipsAreEqual(source, VorbisPlugin.Load(_pathToFile));
            using (var stream = new VorbisReadStream(_pathToFile))
            {
                Assert.AreEqual(5000, stream.Read(new float[20000]));
            }
        }

        private void AssertThrowsNotOggStream(byte[] bytes)
        {
            File.WriteAllBytes(_pathToFile, bytes);
            TestDelegate[] calls =
            {
                () => VorbisPlugin.Load(_pathToFile),
                () => VorbisPlugin.ToAudioClip(bytes, "Invalid"),
                () => new VorbisReadStream(_pathToFile),
            };
            foreach (TestDelegate call in calls)
            {
                var exception = Assert.Throws<NativeErrorException>(call);
                Assert.AreEqual(NativeErrorCode.ERROR_INPUT_FILESTREAM_IS_NOT_OGG_STREAM, exception.NativeErrorCode);
            }
        }

        private static AudioClip CreateSineClip(int samples, int channels)
        {
            float[] data = new float[samples * channels];
            for (int i = 0; i < samples; ++i)
            {
                data[i * channels] = 0.5f * Mathf.Sin(i * 0.05f);
                if (channels == 2)
                {
                    data[i * channels + 1] = 0.25f * Mathf.Sin(i * 0.02f);
                }
            }
            AudioClip clip = AudioClip.Create("Sine", samples, channels, 44100, false);
            clip.SetData(data, 0);
            return clip;
        }

        private static float[] GetSamples(AudioClip clip)
        {
            float[] samples = new float[clip.samples * clip.channels];
            Assert.IsTrue(clip.GetData(samples, 0));
            return samples;
        }

        private static void AssertClipsAreEqual(AudioClip expected, AudioClip actual)
        {
            Assert.AreEqual(expected.channels, actual.channels);
            Assert.AreEqual(expected.frequency, actual.frequency);
            Assert.AreEqual(expected.samples, actual.samples);
            AssertSamplesAreEqual(GetSamples(expected), GetSamples(actual));
        }

        private static void AssertSamplesAreEqual(float[] expected, float[] actual)
        {
            Assert.AreEqual(expected.Length, actual.Length);
            for (int i = 0; i < expected.Length; ++i)
            {
                Assert.AreEqual(expected[i], actual[i], 0.1f, "Wrong sample value at " + i);
            }
        }
    }
}
