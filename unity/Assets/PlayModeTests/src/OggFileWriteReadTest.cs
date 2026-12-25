using NUnit.Framework;
using System.IO;
using UnityEngine;

namespace PlayModeTests
{
    public class OggFileWriteReadTest
    {
        private string _filesFolder;

        [SetUp]
        public void SetUp()
        {
            _filesFolder = Path.Combine(Application.persistentDataPath, Consts.TEST_FILE_DIR_NAME);
            Directory.CreateDirectory(_filesFolder);
        }

        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_STEREO_48000HZ)]
        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_MONO_48000HZ)]
        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_STEREO_44100HZ)]
        [TestCase(Consts.SOURCE_AUDIO_CLIP_RESOURCES_PATH_MONO_44100HZ)]
        public void SaveLoadAndSaveWork(string sourceAudioClipPath)
        {
            AudioClip sourceAudioClip = Resources.Load<AudioClip>(sourceAudioClipPath);
            string pathToFile = Path.Combine(_filesFolder, sourceAudioClip.name) + ".ogg";
            OggVorbis.VorbisPlugin.Save(pathToFile, sourceAudioClip);
            AudioClip audioClip = OggVorbis.VorbisPlugin.Load(pathToFile);
            OggVorbis.VorbisPlugin.Save(Path.Combine(_filesFolder, sourceAudioClip.name) + "_1.ogg", audioClip);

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