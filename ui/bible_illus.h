#ifndef BIBLE_ILLUS_H
#define BIBLE_ILLUS_H

typedef struct {
    const char *file;
    const char *title;
    const char *artist;
    int book;
    int ch_start;
    int ch_end;
} BibleIllus;

#define BIBLE_ILLUS_COUNT 71
static const BibleIllus BIBLE_ILLUS[BIBLE_ILLUS_COUNT] = {
    { "p001.jpg", "The Creation of Light", "Gustave Dore, 1866", 0, 1, 1 },
    { "p002.jpg", "The Creation of Eve", "Gustave Dore, 1866", 0, 2, 2 },
    { "p003.jpg", "Driven Out of Eden", "Gustave Dore, 1866", 0, 3, 3 },
    { "p004.jpg", "Cain and Abel", "Gustave Dore, 1866", 0, 4, 5 },
    { "p005.jpg", "The Great Flood", "Gustave Dore, 1866", 0, 6, 7 },
    { "p006.jpg", "The Dove Sent from the Ark", "Gustave Dore, 1866", 0, 8, 10 },
    { "p007.jpg", "The Tower of Babel", "Gustave Dore, 1866", 0, 11, 11 },
    { "p008.jpg", "Abraham Journeys to Canaan", "Gustave Dore, 1866", 0, 12, 17 },
    { "p009.jpg", "Abraham and the Three Angels", "Gustave Dore, 1866", 0, 18, 21 },
    { "p010.jpg", "The Trial of Abraham's Faith", "Gustave Dore, 1866", 0, 22, 27 },
    { "p011.jpg", "Jacob's Dream at Bethel", "Gustave Dore, 1866", 0, 28, 31 },
    { "p012.jpg", "Jacob Wrestles with the Angel", "Gustave Dore, 1866", 0, 32, 36 },
    { "p013.jpg", "Joseph Sold by His Brothers", "Gustave Dore, 1866", 0, 37, 40 },
    { "p014.jpg", "Joseph Before Pharaoh", "Gustave Dore, 1866", 0, 41, 50 },
    { "p015.jpg", "The Finding of Moses", "Gustave Dore, 1866", 1, 1, 6 },
    { "p016.jpg", "Moses and Aaron Before Pharaoh", "Gustave Dore, 1866", 1, 7, 13 },
    { "p017.jpg", "Crossing of the Red Sea", "Gustave Dore, 1866", 1, 14, 16 },
    { "p018.jpg", "Moses Strikes the Rock", "Gustave Dore, 1866", 1, 17, 18 },
    { "p019.jpg", "The Law on Mount Sinai", "Gustave Dore, 1866", 1, 19, 31 },
    { "p020.jpg", "Moses Descending Mount Sinai", "Gustave Dore, 1866", 1, 32, 40 },
    { "p021.jpg", "The Bronze Serpent", "Gustave Dore, 1866", 3, 1, 36 },
    { "p022.jpg", "Crossing the Jordan River", "Gustave Dore, 1866", 5, 1, 5 },
    { "p023.jpg", "The Walls of Jericho", "Gustave Dore, 1866", 5, 6, 24 },
    { "p024.jpg", "Gideon Chooses 300 Men", "Gustave Dore, 1866", 6, 1, 12 },
    { "p025.jpg", "Samson and the Lion", "Gustave Dore, 1866", 6, 13, 21 },
    { "p026.jpg", "Ruth and Boaz", "Gustave Dore, 1866", 7, 1, 4 },
    { "p027.jpg", "David and Goliath", "Gustave Dore, 1866", 8, 1, 17 },
    { "p028.jpg", "David and Jonathan", "Gustave Dore, 1866", 8, 18, 31 },
    { "p029.jpg", "David Mourns Absalom", "Gustave Dore, 1866", 9, 1, 24 },
    { "p030.jpg", "The Judgment of Solomon", "Gustave Dore, 1866", 10, 1, 16 },
    { "p031.jpg", "Elijah Fed by an Angel", "Gustave Dore, 1866", 10, 17, 22 },
    { "p032.jpg", "Elijah's Chariot of Fire", "Gustave Dore, 1866", 11, 1, 25 },
    { "p033.jpg", "Building the Temple", "Gustave Dore, 1866", 12, 1, 29 },
    { "p034.jpg", "Solomon and the Queen of Sheba", "Gustave Dore, 1866", 13, 1, 36 },
    { "p035.jpg", "Ezra in Prayer", "Gustave Dore, 1866", 14, 1, 10 },
    { "p036.jpg", "Nehemiah Views Jerusalem", "Gustave Dore, 1866", 15, 1, 13 },
    { "p037.jpg", "Esther Before the King", "Gustave Dore, 1866", 16, 1, 10 },
    { "p038.jpg", "Job and His Friends", "Gustave Dore, 1866", 17, 1, 42 },
    { "p039.jpg", "A Psalm of Prayer and Trust", "Gustave Dore, 1866", 18, 1, 150 },
    { "p040.jpg", "The Wisdom of Solomon", "Gustave Dore, 1866", 19, 1, 31 },
    { "p041.jpg", "The Prophet Isaiah", "Gustave Dore, 1866", 22, 1, 66 },
    { "p042.jpg", "The Prophet Jeremiah", "Gustave Dore, 1866", 23, 1, 52 },
    { "p043.jpg", "Lament over Jerusalem", "Gustave Dore, 1866", 24, 1, 5 },
    { "p044.jpg", "The Valley of Dry Bones", "Gustave Dore, 1866", 25, 1, 48 },
    { "p045.jpg", "The Fiery Furnace", "Gustave Dore, 1866", 26, 1, 4 },
    { "p046.jpg", "The Writing on the Wall", "Gustave Dore, 1866", 26, 5, 5 },
    { "p047.jpg", "Daniel in the Lions' Den", "Gustave Dore, 1866", 26, 6, 12 },
    { "p048.jpg", "The Prophet Amos", "Gustave Dore, 1866", 29, 1, 9 },
    { "p049.jpg", "Jonah and the Great Fish", "Gustave Dore, 1866", 31, 1, 4 },
    { "p050.jpg", "The Prophet Micah", "Gustave Dore, 1866", 32, 1, 7 },
    { "p051.jpg", "Vision of the Four Chariots", "Gustave Dore, 1866", 37, 1, 14 },
    { "p052.jpg", "The Nativity", "Gustave Dore, 1866", 39, 1, 2 },
    { "p053.jpg", "The Baptism of Jesus", "Gustave Dore, 1866", 39, 3, 4 },
    { "p054.jpg", "The Sermon on the Mount", "Gustave Dore, 1866", 39, 5, 13 },
    { "p055.jpg", "Jesus Walks on the Sea", "Gustave Dore, 1866", 39, 14, 16 },
    { "p056.jpg", "The Transfiguration", "Gustave Dore, 1866", 39, 17, 20 },
    { "p057.jpg", "Entry into Jerusalem", "Gustave Dore, 1866", 39, 21, 25 },
    { "p058.jpg", "The Last Supper", "Gustave Dore, 1866", 39, 26, 26 },
    { "p059.jpg", "Darkness at Calvary", "Gustave Dore, 1866", 39, 27, 28 },
    { "p060.jpg", "Calming the Tempest", "Gustave Dore, 1866", 40, 1, 16 },
    { "p061.jpg", "The Annunciation", "Gustave Dore, 1866", 41, 1, 1 },
    { "p062.jpg", "Return of the Prodigal Son", "Gustave Dore, 1866", 41, 2, 24 },
    { "p063.jpg", "The Marriage at Cana", "Gustave Dore, 1866", 42, 1, 3 },
    { "p064.jpg", "The Woman at the Well", "Gustave Dore, 1866", 42, 4, 12 },
    { "p065.jpg", "Agony in Gethsemane", "Gustave Dore, 1866", 42, 13, 21 },
    { "p066.jpg", "The Ascension", "Gustave Dore, 1866", 43, 1, 1 },
    { "p067.jpg", "Pentecost", "J. Schnorr von Carolsfeld, 1860", 43, 2, 8 },
    { "p068.jpg", "St. Paul Preaching", "Gustave Dore, 1866", 43, 9, 28 },
    { "p069.jpg", "St. Paul in Prison", "Gustave Dore, 1866", 44, 1, 16 },
    { "p070.jpg", "Vision of St. John", "Gustave Dore, 1866", 65, 1, 20 },
    { "p071.jpg", "The New Jerusalem", "J. Schnorr von Carolsfeld, 1860", 65, 21, 22 },
};

#endif
