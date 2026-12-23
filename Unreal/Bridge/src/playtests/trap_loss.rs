//! Force a real trap loss without looking at hidden mine locations. The test
//! player sees only the same public cells and cursor as the Unreal renderer.
use super::*;

fn public_grid(p: &Play) -> (Vec<Vec<i32>>, (usize, usize)) {
    let board = crate::boards::view(&p.s.state).unwrap();
    (
        serde_json::from_value(board["grid"].clone()).unwrap(),
        serde_json::from_value(board["cursor"].clone()).unwrap(),
    )
}

#[test]
#[ignore = "play a full trap loss through the original result cooldown"]
fn trap_impact_reveals_the_board_only_on_loss() {
    let mut p = Play::enter(&Kind::Minesweeper, 3);
    let (_, (r, c)) = public_grid(&p);
    // Mark a neighbor of the opening plate. Quest guarantees this tile is
    // safe, so keeping it covered prevents a lucky win while probing traps.
    p.frames(10);
    p.tap("Right", 5);
    p.tap("F", 9);
    p.tap("Left", 5);
    p.tap("Enter", 20);
    let (opening, _) = public_grid(&p);
    assert_eq!(opening[r][c], 0);
    assert_eq!(opening[r][c + 1], -2);
    let mut first = true;
    let impact = loop {
        let (grid, cursor) = public_grid(&p);
        assert!(grid.iter().flatten().all(|v| (-2..=8).contains(v)));
        let target = grid
            .iter()
            .enumerate()
            .flat_map(|(row, cells)| {
                cells
                    .iter()
                    .enumerate()
                    .filter(|(_, value)| **value == -1)
                    .map(move |(col, _)| (row, col))
            })
            .min_by_key(|(row, col)| row.abs_diff(cursor.0) + col.abs_diff(cursor.1))
            .expect("there must be a covered mine");
        p.go_to(cursor, target, 5);
        if first {
            p.tap("F", 9);
            p.tap("Enter", 8);
            assert_eq!(public_grid(&p).0[target.0][target.1], -2);
            p.tap("F", 9);
            first = false;
        }
        assert_eq!(public_grid(&p).0[target.0][target.1], -1);
        p.tap("Enter", 10);
        if p.done() {
            break target;
        }
        assert!(public_grid(&p).0[target.0][target.1] >= 0);
    };
    let (revealed, cursor) = public_grid(&p);
    let board = crate::boards::view(&p.s.state).unwrap();
    assert_eq!(board["outcome"], "Loss");
    assert_eq!(board["forfeit"], false);
    assert_eq!(cursor, impact);
    assert_eq!(revealed[cursor.0][cursor.1], -3);
    assert_eq!(revealed[r][c + 1], -2);
    assert_eq!(
        revealed.iter().flatten().filter(|v| **v == -3).count(),
        board["total"].as_u64().unwrap() as usize
    );
    p.frames(35);
    if let Some(tape) = &p.tape {
        tape.write("TrapsLoss");
    }
    assert!(!p.finish("TrapsLoss", AchievementId::MinesweeperMaster));
}
