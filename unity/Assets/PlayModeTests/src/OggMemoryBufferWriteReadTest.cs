using NUnit.Framework;
using System.IO;
using UnityEngine;

namespace PlayModeTests
{
    public class OggMemoryBufferWriteReadTest
    {
        private string _filesFolder;

        [SetUp]
        public void SetUp()
        {
            _filesFolder = Path.Combine(Application.persistentDataPath, Consts.TEST_FILE_DIR_NAME);
            Directory.CreateDirectory(_filesFolder);
        }

        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_STEREO_48000HZ + ".ogg")]
        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_MONO_48000HZ + ".ogg")]
        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_STEREO_44100HZ + ".ogg")]
        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_MONO_44100HZ + ".ogg")]
        public void ToAudioClipToBytesAndToAudioClipWork(string sourceAudioClipPath)
        {
            byte[] sourceAudioBytes = Support.StreamingAssets.StreamingAssetsHelper.LoadFileFromStreamingAssets(sourceAudioClipPath);
            AudioClip sourceAudioClip = OggVorbis.VorbisPlugin.ToAudioClip(sourceAudioBytes, "AudioClip");
            byte[] bytes = OggVorbis.VorbisPlugin.GetOggVorbis(sourceAudioClip);
            AudioClip audioClip = OggVorbis.VorbisPlugin.ToAudioClip(bytes, "AudioClip");

            Assert.AreEqual(sourceAudioClip.channels, audioClip.channels);
            Assert.AreEqual(sourceAudioClip.frequency, audioClip.frequency);

            Assert.AreEqual(sourceAudioClip.samples, audioClip.samples);
            Assert.AreEqual(sourceAudioClip.length, audioClip.length, 0.1);

            float[] samplesFromResourcesFile = new float[sourceAudioClip.samples * sourceAudioClip.channels];
            Assert.IsTrue(sourceAudioClip.GetData(samplesFromResourcesFile, 0));
            float[] samplesFromLoadedOggFile = new float[audioClip.samples * audioClip.channels];
            Assert.IsTrue(audioClip.GetData(samplesFromLoadedOggFile, 0));

            for (int i = 0; i < samplesFromResourcesFile.Length; ++i)
            {
                // Negated, so that NaN fails too
                if (!(Mathf.Abs(samplesFromResourcesFile[i] - samplesFromLoadedOggFile[i]) <= 0.2f))
                {
                    Assert.Fail($"Wrong sample value at {i}: {samplesFromResourcesFile[i]} and {samplesFromLoadedOggFile[i]}");
                }
            }
        }
    }
}