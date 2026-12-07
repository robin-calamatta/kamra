"""KAMRA - the characters' lines, said the way people actually talk: shorter, looser, contractions, quicker.

Keys are the LOCTEXT keys in Source/Kamra/Game/KamraStory.cpp (the captions) and the voice script's LINES.
Apply both with:  python Tools/Voice/apply_casual.py
"""
CASUAL = {
    # Mr. Harrow, at the piano - charming, a bit drunk
    'H0a': "Harrow. Guest, yes. I'm waiting on my wife, she's gone up to change for dinner. When'd I check in? Oh, I never checked out, old man. Not quite the same thing, is it.",
    'H0b': "Marvellous place. You know the east wing? Quiet hours. They're awfully strict about the quiet hours.",
    'H1a': "My wife? Still changing. Since nineteen fifty-five, if you want to be tiresome about it. You've been here before, haven't you. You sat right there. You liked this one.",
    'H1b': "The fire? There wasn't a fire. There was a storm, and the doctor, and the doors locked from outside. Fire's just what they wrote down after.",
    'H2a': "Sorry, have we met? You staff? You've got the look of staff. No... a patient. It's the hands.",
    'H2b': "Voss used to sit right where you are and listen to me play. Said music was a corridor you could walk back down. Never cared for corridors, myself.",
    'H3a': "She's not coming down, is she. My wife. I've known for years. It's just easier to wait. You'd know, Danny.",
    'H3b': "Everyone at the table tonight, you've met. Don't sit at the head. That chair's not for you.",
    # Arthur Bell - plain, tired, kind
    'A0a': "You're the new man, then. Inspection? They told me I'd walked out on the place. I'm still here, aren't I? Somebody's got to keep the boiler going.",
    'A0b': "It changes at night. Not much. A door here, a door there. Stick to the rooms you know. Stay out of the labyrinth after dark. And the east wing. You'll want to go in. Don't.",
    'A1a': "Have we met? I know your face. From down the valley, maybe. From before.",
    'A1b': "Something walks about above the third floor at night. There's nothing above the third floor. I go up with a torch and it's just the roof, and the snow, and the footsteps keep going underneath me.",
    'A2a': "You always come back, Danny. Every winter. Every time. Inspector this year, is it? Last year you were a guest. Year before that you said you were the doctor.",
    'A2b': "I used to walk you round the labyrinth. Holding your arm. You'd stop at the little door and cry, and you never once opened it.",
    'A3a': "I'm not the caretaker. Never was. I did nights on Ward C. You knew that. You got my name off a mailbox down in the valley.",
    'A3b': "You had the lighter. Nobody knows how you got hold of it. I got Evelyn as far as the stairs. Couldn't get her any further.",
    # Evelyn - close, soft
    'E0a': "Daniel. You came. I knew you would. ... So you remember that much.",
    'E0b': "It's warm in here. Stay in the warm, Daniel. Don't go out to the labyrinth. Please. Not this time.",
    'E1a': "Do I know you? ... Sorry. Are you a guest? Should you be in this part of the building?",
    'E1b': "The east wing's closed. There was an accident. I'm not meant to talk about it. ... You're not meant to be out of your room.",
    'E2a': "You think I was your wife. ... I sat with you three years, Daniel. Held your hand when you couldn't sleep. That's not nothing. But it's not that.",
    'E2b': "Voss thinks if you walk the room enough times you'll remember. I think every time you walk it, you build a new one. You're good at rooms.",
    'E3a': "You promised you wouldn't leave me here. ... You left Charlotte. Then you left me. You're good at leaving, Danny.",
    'E3b': "There's smoke in the corridor. Can you smell it? You always can. It's the fourteenth of December. It's always the fourteenth.",
    # Dr. Voss - calm, close, unhurried but not slow
    'V0': "Mister Mercer. We've been expecting you. Your keys are all here. Take your time. Everyone does.",
    'V1': "You keep asking what happened here. ... You've never once asked what you did.",
    'V2': "It'll be cold in the labyrinth tonight. Dress warm. And when you get to the little door - this time, open it.",
    'V3': "You know who I am. You always have. Sit down, Daniel. Tell me about your sister.",
    'V4': "You shouldn't have come up. ... There's one room left on the board. You know which. Your room's ready, Mister Mercer.",
    'VossAnswer': "I'm the only one who ever understood you, Daniel. I'm also the reason you're still here. Both are true. Pick the one you can live with.",
    'W4': "He's by the desk now. He's looking at the phone. Don't turn round, Daniel.",
    'PhoneOperator': "Operator. The manager's safe? Mister Voss always set it to the night it happened. Day, then month. Anything else?",
    'PhoneVoss': "Ward C, nurses' station. Fourteen, is that you? You should be in your room, Daniel. We've been expecting your call.",
}
