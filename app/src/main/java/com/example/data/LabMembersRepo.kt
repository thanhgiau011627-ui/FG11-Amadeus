package com.example.data

import androidx.annotation.DrawableRes
import androidx.compose.ui.graphics.Color
import com.example.R

data class LabMemberRecord(
    val id: Int,
    val codename: String,
    val fullName: String,
    val roleTitle: String,
    val divergenceNote: String,
    val iconicLine: String,
    val accentColor: Color,
    @DrawableRes val avatarRes: Int
)

object LabMembersRepo {
    val members: List<LabMemberRecord> = listOf(
        LabMemberRecord(
            1, "HOUOUIN KYOUMA", "Okabe Rintarou",
            "Founder / Mad Scientist",
            "Reading Steiner @ 1.048596%",
            "Deceive the world. That is what you must do to deceive yourself.",
            Color(0xFFFF3B5C), R.drawable.lab_avatar_1
        ),
        LabMemberRecord(
            2, "HOSTAGE / MAYUSHII", "Shiina Mayuri",
            "Lab Mem 002 / Hostage",
            "Tutturu~ Pocket Watch Anchor",
            "Mayushii desu~ Tutturu~!",
            Color(0xFFFFB347), R.drawable.lab_avatar_2
        ),
        LabMemberRecord(
            3, "SUPER HACKER", "Hashida Itaru (Daru)",
            "Lab Mem 003 / IBN 5100 Link",
            "SERN Backdoor & Divergence Plotter",
            "Hacking to the Gate!",
            Color(0xFF4EA8DE), R.drawable.lab_avatar_3
        ),
        LabMemberRecord(
            4, "CHRISTINA", "Makise Kurisu",
            "Lab Mem 004 / Amadeus Core",
            "Time Leap Machine & Amadeus Sync",
            "I am NOT your assistant! And don't call me Christina!",
            Color(0xFFE056FD), R.drawable.lab_avatar_4
        ),
        LabMemberRecord(
            5, "SHINING FINGER", "Kiryu Moeka",
            "Lab Mem 005 / FB Courier",
            "IBN 5100 Pursuit & Rounder Link",
            "D-Mail... must be traced.",
            Color(0xFFBB8FCE), R.drawable.lab_avatar_5
        ),
        LabMemberRecord(
            6, "FAIRY", "Urushibara Luka",
            "Lab Mem 006 / Yanabayashi",
            "D-Mail Butterflies Across Worldlines",
            "El Psy Kongroo...",
            Color(0xFFA3E4D7), R.drawable.lab_avatar_6
        ),
        LabMemberRecord(
            7, "FAIRIST", "Faris NyanNyan (Akiha Rumiho)",
            "Lab Mem 007 / Akiba Queen",
            "RaiNet & Original IBN 5100 Keeper",
            "Nyan~ Akiba's rule is mine, Okabe-chan!",
            Color(0xFFFF69B4), R.drawable.lab_avatar_7
        ),
        LabMemberRecord(
            8, "PART-TIME WARRIOR", "Amane Suzuha",
            "Lab Mem 008 / Time Traveler",
            "2036 Delta / Alpha Descent",
            "See you in another worldline, Uncle Okarin.",
            Color(0xFF52B788), R.drawable.lab_avatar_8
        )
    )

    fun avatarForMemberId(id: Int): Int =
        members.firstOrNull { it.id == id }?.avatarRes ?: R.drawable.lab_avatar_4
}
