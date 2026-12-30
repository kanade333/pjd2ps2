// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;

namespace PspSaveManager.Core
{
    public enum Level { Info, Good, Warning, Error }

    /// <summary>Everything the core can say. The core never holds a sentence: the interface translates these codes.</summary>
    public enum Code
    {
        // Import
        ImportStart, ImportDone, ImportNothing, SaveAdded, SaveReplaced, LooseAdded, NeighbourAdded, OthersListed, ImportFailed,
        NotASaveFolder, FileMissing, FileUnreadable, FolderUnreadable, FileTooBig, FileEmpty, TooManyFiles,
        ArchiveOpened, ArchiveUnreadable, ArchiveEmpty, ArchiveNeedsTar, ArchiveTooBig, ArchiveBadName, ArchiveLockedFile, ArchiveBadFile, ArchiveCut, ArchiveTooDeep,
        // What is wrong with a file
        FileCorrupt, FileCut, FileDamagedInside, AudioNoSound, AudioDamaged, PictureDamaged, NameMismatch,
        // Game programs
        ProgramAdded, ProgramNoId, ProgramEncrypted, ProgramUnusable,
        // PARAM.SFO
        SfoMissing, SfoNotSfo, SfoTruncated, SfoNoParams, SfoIntact, SfoAltered, SfoNoHash,
        // Analysis
        AnalysisStart, AnalysisDone, KeyMalformed, KeyMismatchFallback, KeyMismatch, KeyFound, KeyNotNeeded, KeyNotProven, ProgramOtherGame,
        FileVerified, FileVerifiedByContent, FileDamaged, FileAlreadyDecrypted, FileNotEncrypted, FileNotOnDisk, FileTooShort, FileNoHash,
        LooseReadable, LooseRandom,
        // Decryption
        DecryptStart, FileDecrypted, FileNotDecrypted, DecryptDone, DecryptNothing,
        // Export
        ExportStart, ExportDone, ExportNothing, ExportOverSource, ExportFailed, ExportCheckFailed, ExportWithoutPrograms, PackLocked, PackLeft, PackNothing, PackNotReady,
        OriginalsIntact, OriginalChanged, OriginalGone,
        // Extraction
        ExtractStart, FileExtracted, FileExtractedAs, FileRenamed, FileSame, FileNotExtracted, FileExtractedCorrupt, ExtractDone, ExtractNothing, ExtractInsideSource,
        // Custom Content Library
        ShelfAdded, ShelfAddedMany, ShelfAlready, ShelfFailed, ShelfUnreadable, ShelfRemoved, ShelfSaved, ShelfCheckOk, ShelfFileMissing, ShelfFileChanged, ShelfNoProgram,
        // Levels
        LevelsFound, LevelsTwice, LevelRenamed, LevelsRenamed, MusicChosen, MusicNotMp3, DiscAdded, DiscFull,
        // General
        Cleared, Cancelled, Unexpected
    }

    public sealed class Message
    {
        public readonly Level Level;
        public readonly Code Code;
        public readonly object[] Args;
        public readonly DateTime Time = DateTime.Now;

        public Message(Level level, Code code, params object[] args)
        {
            Level = level;
            Code = code;
            Args = args;
        }
    }

    /// <summary>An expected failure, explained by a code the interface can translate.</summary>
    public sealed class SaveException : Exception
    {
        public readonly Code Code;
        public readonly object[] Args;

        public SaveException(Code code, params object[] args) : base(code.ToString())
        {
            Code = code;
            Args = args;
        }
    }
}
